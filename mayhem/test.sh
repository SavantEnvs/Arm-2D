#!/usr/bin/env bash
# mayhem/test.sh — RUN the known-answer self-test built by build.sh and map it to CTRF.
set -uo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
cd "$SRC"

# emit_ctrf <tool> <passed> <failed> [skipped] [pending] [other]
# Writes a CTRF report (file + stdout `CTRF {...}` marker) and returns non-zero iff failed>0.
emit_ctrf() {
  local tool="$1" passed="$2" failed="$3" skipped="${4:-0}" pending="${5:-0}" other="${6:-0}"
  local tests=$(( passed + failed + skipped + pending + other ))
  cat > "${CTRF_REPORT:-$SRC/ctrf-report.json}" <<JSON
{
  "results": {
    "tool": { "name": "$tool" },
    "summary": {
      "tests": $tests,
      "passed": $passed,
      "failed": $failed,
      "pending": $pending,
      "skipped": $skipped,
      "other": $other
    }
  }
}
JSON
  printf 'CTRF {"results":{"tool":{"name":"%s"},"summary":{"tests":%d,"passed":%d,"failed":%d,"pending":%d,"skipped":%d,"other":%d}}}\n' \
    "$tool" "$tests" "$passed" "$failed" "$pending" "$skipped" "$other"
  [ "$failed" -eq 0 ]
}

RUNNER="$SRC/mayhem/build/selftest"
[ -x "$RUNNER" ] || { echo "missing $RUNNER (build.sh must build it)" >&2; emit_ctrf "arm2d-selftest" 0 1 0; exit 1; }
out=$("$RUNNER" 2>&1) ; echo "$out"
passed=$(printf '%s\n' "$out" | grep -c '^PASS ')
failed=$(printf '%s\n' "$out" | grep -c '^FAIL ')
# the self-test must report its own summary line; a neutered binary prints nothing => fail
if ! printf '%s\n' "$out" | grep -q '^SUMMARY '; then failed=$((failed + 1)); fi
[ "$passed" -ge 8 ] || failed=$((failed + 1))
emit_ctrf "arm2d-selftest" "$passed" "$failed" 0
