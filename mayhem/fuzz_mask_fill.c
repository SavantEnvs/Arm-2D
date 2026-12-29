/* Colour fills through a mask (with optional opacity) and the reverse-colour filter on
 * gray8/rgb565/cccn888 targets. */
#include "harness_common.h"

int LLVMFuzzerInitialize(int *argc, char ***argv)
{
    (void)argc; (void)argv;
    harness_init();
    return 0;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    if (size < 20) return -1;
    reader_t r = {data, size};
    uint8_t sel = rd8(&r);
    int fmt = sel % 3;
    int op = (sel / 3) % 5;
    uint8_t scheme = fmt == 0 ? ARM_2D_COLOUR_GRAY8 : fmt == 1 ? ARM_2D_COLOUR_RGB565 : ARM_2D_COLOUR_CCCN888;
    uint32_t colour = rd8(&r) | (rd8(&r) << 8) | (rd8(&r) << 16);
    uint8_t chOpacity = rd8(&r);
    arm_2d_region_t region = rd_region(&r);

    arm_2d_tile_t troot, tchild, mroot, mchild;
    const arm_2d_tile_t *tgt = make_tile(&troot, &tchild, g_buf_target, &r, scheme);
    const arm_2d_tile_t *msk = make_tile(&mroot, &mchild, g_buf_mask, &r, ARM_2D_COLOUR_MASK_A8);
    fill_buf(g_buf_target, &r, 1);
    fill_buf(g_buf_mask, &r, 2);

#define MASKFILL(F, T)                                                                             \
    do {                                                                                           \
        if (op == 0) arm_2dp_##F##_fill_colour_with_mask_only(NULL, tgt, &region, msk, ((T){.tValue = colour})); \
        else arm_2dp_##F##_fill_colour_with_mask_and_opacity_only(NULL, tgt, &region, msk,         \
                                                                  ((T){.tValue = colour}), chOpacity);           \
    } while (0)

    if (op <= 1) {
        switch (fmt) {
        case 0: MASKFILL(gray8, arm_2d_color_gray8_t); break;
        case 1: MASKFILL(rgb565, arm_2d_color_rgb565_t); break;
        default: MASKFILL(cccn888, arm_2d_color_cccn888_t); break;
        }
    } else if (op == 2 || op == 3) {
        switch (fmt) {
        case 0: arm_2dp_gray8_fill_colour_with_mask_only(NULL, tgt, NULL, msk, ((arm_2d_color_gray8_t){.tValue = colour})); break;
        case 1: arm_2dp_rgb565_fill_colour_with_mask_only(NULL, tgt, NULL, msk, ((arm_2d_color_rgb565_t){.tValue = colour})); break;
        default: arm_2dp_cccn888_fill_colour_with_mask_only(NULL, tgt, NULL, msk, ((arm_2d_color_cccn888_t){.tValue = colour})); break;
        }
    } else {
        /* NOTE: the IIR blur filters are intentionally not fuzzed here: on a root tile they hit
         * arm_2d_target_tile_is_new_frame() (__arm_2d_tile.c:732), which dereferences a NULL virtual
         * screen. See mayhem/known-findings/iir_blur_root_tile. */
        if (fmt == 1) arm_2dp_rgb565_filter_reverse_colour(NULL, tgt, &region);
        else if (fmt == 2) arm_2dp_cccn888_filter_reverse_colour(NULL, tgt, &region);
        else return 0;
    }
    FINISH();
    return 0;
}
