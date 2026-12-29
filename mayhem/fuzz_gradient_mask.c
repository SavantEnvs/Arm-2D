/* Alpha-gradient + mask colour fills (4pts/3pts/vertical/horizontal, +opacity) on
 * gray8 / rgb565 / cccn888 targets. Reaches the region-intersection code fixed in
 * upstream 858378a0ba. */
#include "harness_common.h"

int LLVMFuzzerInitialize(int *argc, char ***argv)
{
    (void)argc; (void)argv;
    harness_init();
    return 0;
}

#define GRAD(FMT, COLTYPE, KIND, SAMPLES)                                                          \
    do {                                                                                           \
        if (opac)                                                                                  \
            arm_2dp_##FMT##_fill_colour_with_##KIND##_alpha_gradient_mask_and_opacity(             \
                NULL, tgt, &region, msk, ((COLTYPE){.tValue = colour}), chOpacity, SAMPLES);                     \
        else                                                                                       \
            arm_2dp_##FMT##_fill_colour_with_##KIND##_alpha_gradient_and_mask(                     \
                NULL, tgt, &region, msk, ((COLTYPE){.tValue = colour}), SAMPLES);                                \
    } while (0)

#define KINDS(FMT, COLTYPE)                                                                        \
    switch (kind) {                                                                                \
    case 0: GRAD(FMT, COLTYPE, 4pts, s4); break;                                                   \
    case 1: GRAD(FMT, COLTYPE, 3pts, s3); break;                                                   \
    case 2: GRAD(FMT, COLTYPE, vertical, s2); break;                                               \
    default: GRAD(FMT, COLTYPE, horizontal, s2); break;                                            \
    }

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    if (size < 24) return -1;
    reader_t r = {data, size};
    uint8_t sel = rd8(&r);
    int fmt = sel % 3;
    int kind = (sel / 3) % 4;
    int opac = (sel / 12) & 1;

    uint8_t scheme = fmt == 0 ? ARM_2D_COLOUR_GRAY8 : fmt == 1 ? ARM_2D_COLOUR_RGB565 : ARM_2D_COLOUR_CCCN888;
    uint32_t colour = rd8(&r) | (rd8(&r) << 8) | (rd8(&r) << 16);
    uint8_t chOpacity = rd8(&r);
    arm_2d_alpha_samples_4pts_t s4 = {.chAlpha = {rd8(&r), rd8(&r), rd8(&r), rd8(&r)}};
    arm_2d_alpha_samples_3pts_t s3 = {.chAlpha = {s4.chAlpha[0], s4.chAlpha[1], s4.chAlpha[2]}};
    arm_2d_alpha_samples_2pts_t s2;
    memset(&s2, 0, sizeof(s2));
    s2.chLeft = s4.chAlpha[0];
    s2.chRight = s4.chAlpha[3];
    arm_2d_region_t region = rd_region(&r);

    arm_2d_tile_t troot, tchild, mroot, mchild;
    const arm_2d_tile_t *tgt = make_tile(&troot, &tchild, g_buf_target, &r, scheme);
    const arm_2d_tile_t *msk = make_tile(&mroot, &mchild, g_buf_mask, &r, ARM_2D_COLOUR_MASK_A8);
    fill_buf(g_buf_target, &r, 1);
    fill_buf(g_buf_mask, &r, 2);

    switch (fmt) {
    case 0: KINDS(gray8, arm_2d_color_gray8_t); break;
    case 1: KINDS(rgb565, arm_2d_color_rgb565_t); break;
    default: KINDS(cccn888, arm_2d_color_cccn888_t); break;
    }
    FINISH();
    return 0;
}
