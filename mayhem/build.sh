#!/usr/bin/env bash
#
# mayhem/build.sh — build the Arm-2D software library (host mode) with the fuzz flags, link each
# harness in mayhem/ against it (fuzzer + -standalone), and build the functional self-test with
# normal flags. Runs in the commit image as `mayhem` in /mayhem; re-runnable and offline.
set -euo pipefail

[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
export SANITIZER_FLAGS DEBUG_FLAGS CC CXX LIB_FUZZING_ENGINE MAYHEM_JOBS COVERAGE_FLAGS

cd "$SRC"
B="$SRC/mayhem/build"
mkdir -p "$B/aux" "$B/normal"

# UBSan relaxations (recorded in the PR), scoped to the translation units that need them and
# passed per source file; ASan and every other UBSan check stay on and halting everywhere.
#  * (the gradient-with-mask code in arm_2d_alpha_blending.c and arm_2d_transform.c also use arm_foreach/
#    arm_using, so they relax pointer-overflow too; transform's reinterpret_q16_s16 and CMSIS
#    arm_sin_q31.c left-shift negative values, so they relax shift-base like arm_cos_q31.c)
#  * pointer-overflow: upstream's `arm_using()`/`arm_irq_safe` macro (Library/Include/arm_2d_utils.h)
#    post-increments a NULL pointer (`*p = NULL; p++ == NULL`) on every operation. Only the units
#    that use the macro (arm_2d.c which includes __arm_2d_core.c, arm_2d_async.c, the PFB helper)
#    relax it, so pointer-overflow bugs in the transform/blend/draw code stay visible.
#  * shift-base: the gradient fills (arm_2d_alpha_blending.c) compute `((int32_t)(a - b)) << 16`
#    on negative values (any falling gradient); CMSIS-DSP arm_cos_q31.c does the same.
[[ "$SANITIZER_FLAGS" == *"-fsanitize="* ]] || SANITIZER_FLAGS=""
relax_for() {  # <source stem> -> extra flags on stdout
  [ -n "$SANITIZER_FLAGS" ] || return 0
  case "$(basename "$1")" in
    arm_2d|arm_2d_async|arm_2d_helper|arm_2d_helper_pfb) echo "-fno-sanitize=pointer-overflow" ;;
    arm_2d_alpha_blending) echo "-fno-sanitize=pointer-overflow,shift-base" ;;
    arm_2d_transform) echo "-fno-sanitize=pointer-overflow,shift-base" ;;
    arm_cos_q31|arm_sin_q31) echo "-fno-sanitize=shift-base" ;;
  esac
}

# Host-mode flags exactly as upstream's CMakeLists (ARM2D_HOST=ON): no CMSIS core needed.
DEFS=(-DHOST '-DARM_SECTION(x)=' -D__va_list=va_list -fms-extensions
      -DRTE_Acceleration_Arm_2D -DRTE_Acceleration_Arm_2D_Alpha_Blending
      -DRTE_Acceleration_Arm_2D_Transform -DRTE_Acceleration_Arm_2D_Filter)
MATH="$SRC/examples/[template][pc][vscode]/platform/math"
INCS=(-I"$SRC/Library/Include" -I"$SRC/Helper/Include" -I"$SRC/mayhem/include" -I"$SRC/mayhem" -I"$MATH")
WARN=(-w)
SRCS=(Library/Source/arm_2d Library/Source/arm_2d_async Library/Source/arm_2d_draw Library/Source/arm_2d_conversion
      Library/Source/arm_2d_helium Library/Source/arm_2d_alpha_blending Library/Source/arm_2d_transform
      Library/Source/arm_2d_filter Helper/Source/arm_2d_helper_pfb Helper/Source/arm_2d_helper Helper/Source/arm_2d_helper_built_in Helper/Source/busy_wheel Helper/Source/arm_2d_asset_white_dot mayhem/platform_stubs
      # CMSIS-DSP sin/cos tables that upstream's host example ships (arm_2d_transform.c calls them)
      "examples/[template][pc][vscode]/platform/math/arm_common_tables" "examples/[template][pc][vscode]/platform/math/arm_sin_f32"
      "examples/[template][pc][vscode]/platform/math/arm_cos_f32" "examples/[template][pc][vscode]/platform/math/arm_sin_q31"
      "examples/[template][pc][vscode]/platform/math/arm_cos_q31")

# 1) the library, sanitized, DWARF 3. Two copies: one with SanitizerCoverage for the libFuzzer
#    binaries (fuzzer-no-link, so the fuzzed code reports coverage), one without for -standalone.
build_lib() {  # <dir> <extra flags...>
  local dir="$1"; shift
  mkdir -p "$B/$dir"
  for s in "${SRCS[@]}"; do
    $CC -O1 $SANITIZER_FLAGS $(relax_for "$s") $DEBUG_FLAGS "$@" "${DEFS[@]}" "${INCS[@]}" "${WARN[@]}" \
        -c "$SRC/$s.c" -o "$B/$dir/$(basename "$s").o" &
    while [ "$(jobs -r | wc -l)" -ge "$MAYHEM_JOBS" ]; do wait -n; done
  done
  wait
  rm -f "$B/$dir/libarm2d.a"
  ar rcs "$B/$dir/libarm2d.a" "$B"/$dir/*.o
}
build_lib fuzz -fsanitize=fuzzer-no-link
build_lib plain

# LeakSanitizer off at build time (leaks are not the bug class fuzzed here)
$CXX $SANITIZER_FLAGS $DEBUG_FLAGS -c "$SRC/mayhem/lsan_off.cc" -o "$B/aux/lsan_off.o"
# libFuzzer's driver for -standalone reproducers is C: compile it as C
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o "$B/aux/standalone_main.o"

# 2) harnesses: fuzzer + standalone
for h in fuzz_gradient_mask fuzz_tile_ops fuzz_transform fuzz_mask_fill fuzz_draw_conv fuzz_pfb; do
  $CC -O1 $SANITIZER_FLAGS $DEBUG_FLAGS "${DEFS[@]}" "${INCS[@]}" "${WARN[@]}" $LIB_FUZZING_ENGINE \
      "$SRC/mayhem/$h.c" "$B/fuzz/libarm2d.a" "$B/aux/lsan_off.o" -lm -o "/mayhem/$h"
  $CC -O1 $SANITIZER_FLAGS $DEBUG_FLAGS "${DEFS[@]}" "${INCS[@]}" "${WARN[@]}" \
      "$SRC/mayhem/$h.c" "$B/aux/standalone_main.o" "$B/plain/libarm2d.a" "$B/aux/lsan_off.o" -lm -o "/mayhem/$h-standalone"
done

# 3) functional self-test: the same library built with NORMAL flags (no sanitizers)
for s in "${SRCS[@]}"; do
  $CC -O1 $COVERAGE_FLAGS "${DEFS[@]}" "${INCS[@]}" "${WARN[@]}" \
      -c "$SRC/$s.c" -o "$B/normal/$(basename "$s").o" &
  while [ "$(jobs -r | wc -l)" -ge "$MAYHEM_JOBS" ]; do wait -n; done
done
wait
$CC -O1 $COVERAGE_FLAGS "${DEFS[@]}" "${INCS[@]}" "${WARN[@]}" "$SRC/mayhem/selftest.c" "$B"/normal/*.o -lm -o "$B/selftest"
