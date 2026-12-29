/* arm_2dp_rgb565_filter_iir_blur() on an ordinary root tile segfaults:
 * arm_2d_target_tile_is_new_frame() (Library/Source/__arm_2d_tile.c:732) reads
 * ptScreen->tInfo, but __arm_2d_tile_get_virtual_screen_or_root_only() returns early for a root
 * tile without setting *ppVirtualScreen, so ptScreen is still NULL. Link against the library. */
#include "arm_2d.h"
static uint16_t buf[8 * 8];
int main(void)
{
    arm_2d_tile_t t = {.tInfo = {.bIsRoot = true, .bHasEnforcedColour = true,
                                 .tColourInfo = {.chScheme = ARM_2D_COLOUR_RGB565}},
                       .tRegion = {.tSize = {8, 8}}, .phwBuffer = buf};
    arm_2d_filter_iir_blur_descriptor_t blur = {0};
    arm_2d_init();
    arm_2dp_rgb565_filter_iir_blur(&blur, &t, NULL, 128);
    return 0;
}
