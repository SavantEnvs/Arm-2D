/* Platform hooks that upstream's helper expects the port to provide on a non-Arm host (see the
 * "for non-arm architecture, you have to implement those functions" note in arm_2d_helper.c).
 * A fixed 1 MHz reference clock that advances one tick per read: deterministic, so an input's
 * result never depends on the host clock. */
#include <stdint.h>

static int64_t s_lTicks;

int64_t arm_2d_helper_get_system_timestamp(void)
{
    return s_lTicks++;
}

uint32_t arm_2d_helper_get_reference_clock_frequency(void)
{
    return 1000000u;
}
