/* Known-answer functional tests for the Arm-2D software pipeline (host build, normal flags).
 * Prints one "PASS <name>" / "FAIL <name>" line per check. */
#include <stdio.h>
#include "arm_2d.h"

static int g_pass, g_fail;
#define CHECK(name, cond)                                                                          \
    do {                                                                                           \
        if (cond) { g_pass++; printf("PASS %s\n", name); }                                         \
        else { g_fail++; printf("FAIL %s\n", name); }                                              \
    } while (0)

static void mk(arm_2d_tile_t *t, void *buf, int w, int h, uint8_t scheme)
{
    memset(t, 0, sizeof(*t));
    t->tInfo.bIsRoot = true;
    t->tInfo.bHasEnforcedColour = true;
    t->tInfo.tColourInfo.chScheme = scheme;
    t->tRegion.tSize.iWidth = w;
    t->tRegion.tSize.iHeight = h;
    t->pchBuffer = buf;
}

int main(void)
{
    static uint16_t dst16[8 * 8];
    static uint8_t dst8[8 * 8], msk[8 * 8];
    static uint16_t src16[4 * 4];
    arm_2d_tile_t t16, t8, tm, ts;
    arm_2d_init();

    /* 1. rgb565 fill through an opaque mask: whole region becomes the colour */
    memset(dst16, 0, sizeof(dst16));
    memset(msk, 255, sizeof(msk));
    mk(&t16, dst16, 8, 8, ARM_2D_COLOUR_RGB565);
    mk(&tm, msk, 8, 8, ARM_2D_COLOUR_MASK_A8);
    arm_2d_region_t full = {{0, 0}, {8, 8}};
    arm_2dp_rgb565_fill_colour_with_mask_only(NULL, &t16, &full, &tm, ((arm_2d_color_rgb565_t){.tValue = 0xF800}));
    arm_2d_op_wait_async(NULL);
    CHECK("mask_fill_opaque_first", dst16[0] == 0xF800);
    CHECK("mask_fill_opaque_last", dst16[63] == 0xF800);

    /* 2. fully transparent mask leaves target untouched */
    memset(dst16, 0, sizeof(dst16));
    memset(msk, 0, sizeof(msk));
    arm_2dp_rgb565_fill_colour_with_mask_only(NULL, &t16, &full, &tm, ((arm_2d_color_rgb565_t){.tValue = 0xF800}));
    arm_2d_op_wait_async(NULL);
    CHECK("mask_fill_transparent", dst16[10] == 0 && dst16[63] == 0);

    /* 3. tile copy into a sub-region lands at the right offset */
    for (int i = 0; i < 16; i++) src16[i] = 0x1000 + i;
    memset(dst16, 0, sizeof(dst16));
    mk(&ts, src16, 4, 4, ARM_2D_COLOUR_RGB565);
    arm_2d_region_t sub = {{2, 3}, {4, 4}};
    arm_2d_rgb16_tile_copy_only(&ts, &t16, &sub);
    arm_2d_op_wait_async(NULL);
    CHECK("copy_origin", dst16[3 * 8 + 2] == 0x1000);
    CHECK("copy_last", dst16[6 * 8 + 5] == 0x100F);
    CHECK("copy_outside_untouched", dst16[0] == 0 && dst16[2 * 8 + 2] == 0 && dst16[3 * 8 + 6] == 0);

    /* 4. gray8 alpha-gradient fill, all samples opaque: colour everywhere; clipped region OK */
    memset(dst8, 0, sizeof(dst8));
    memset(msk, 255, sizeof(msk));
    mk(&t8, dst8, 8, 8, ARM_2D_COLOUR_GRAY8);
    arm_2d_alpha_samples_4pts_t s = {.chAlpha = {255, 255, 255, 255}};
    arm_2d_region_t over = {{-3, -3}, {8, 8}};  /* partly outside the target */
    arm_2dp_gray8_fill_colour_with_4pts_alpha_gradient_and_mask(NULL, &t8, &over, &tm, ((arm_2d_color_gray8_t){.tValue = 200}), s);
    arm_2d_op_wait_async(NULL);
    /* alpha 255 blends as 255/256, so allow rounding */
    CHECK("gradient_inside", dst8[0] >= 196 && dst8[0] <= 200 && dst8[4 * 8 + 4] >= 196 && dst8[4 * 8 + 4] <= 200);
    CHECK("gradient_outside_untouched", dst8[5 * 8 + 5] == 0 && dst8[7 * 8 + 7] == 0);

    /* 5. gradient with all-zero alpha leaves the target untouched */
    memset(dst8, 7, sizeof(dst8));
    arm_2d_alpha_samples_4pts_t z = {.chAlpha = {0, 0, 0, 0}};
    arm_2dp_gray8_fill_colour_with_4pts_alpha_gradient_and_mask(NULL, &t8, &full, &tm, ((arm_2d_color_gray8_t){.tValue = 200}), z);
    arm_2d_op_wait_async(NULL);
    CHECK("gradient_zero_alpha", dst8[0] == 7 && dst8[63] == 7);

    /* 6. reverse colour */
    memset(dst16, 0, sizeof(dst16));
    arm_2dp_rgb565_filter_reverse_colour(NULL, &t16, &full);
    arm_2d_op_wait_async(NULL);
    CHECK("reverse_colour", dst16[0] == 0xFFFF && dst16[63] == 0xFFFF);

    printf("SUMMARY pass=%d fail=%d\n", g_pass, g_fail);
    return g_fail != 0;
}
