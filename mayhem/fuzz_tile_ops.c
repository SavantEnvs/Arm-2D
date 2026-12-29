/* Tile copy / fill / blend / colour-keying / masked copy ops with mirroring, on
 * 8-bit, 16-bit and 32-bit colour tiles incl. clipped child tiles. */
#include "harness_common.h"

int LLVMFuzzerInitialize(int *argc, char ***argv)
{
    (void)argc; (void)argv;
    harness_init();
    return 0;
}

#define BY_FMT(FN_FMT_CALL)                                                                        \
    switch (fmt) {                                                                                 \
    case 0: { FN_FMT_CALL(gray8, arm_2d_color_gray8_t); } break;                                   \
    case 1: { FN_FMT_CALL(rgb565, arm_2d_color_rgb565_t); } break;                                 \
    default: { FN_FMT_CALL(cccn888, arm_2d_color_cccn888_t); } break;                              \
    }

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    if (size < 24) return -1;
    reader_t r = {data, size};
    uint8_t sel = rd8(&r);
    int fmt = sel % 3;
    int op = (sel / 3) % 12;
    uint8_t scheme = fmt == 0 ? ARM_2D_COLOUR_GRAY8 : fmt == 1 ? ARM_2D_COLOUR_RGB565 : ARM_2D_COLOUR_CCCN888;
    uint8_t ratio = rd8(&r);
    uint32_t key = rd8(&r) | (rd8(&r) << 8) | (rd8(&r) << 16);
    arm_2d_region_t region = rd_region(&r);
    int use_region = rd8(&r) & 1;
    const arm_2d_region_t *preg = use_region ? &region : NULL;

    arm_2d_tile_t sroot, schild, troot, tchild, m1, m2;
    const arm_2d_tile_t *src = make_tile(&sroot, &schild, g_buf_source, &r, scheme);
    const arm_2d_tile_t *tgt = make_tile(&troot, &tchild, g_buf_target, &r, scheme);
    /* A mask accompanies the tile it masks, so it has that tile's size: the masked copy/fill
     * loops assert `copy height <= mask height` (e.g. __arm_2d_ll_meta_copy_with_masks.inc:1103),
     * a precondition of the API rather than input validation. */
    make_root_tile(&m1, g_buf_mask, src->tRegion.tSize.iWidth, src->tRegion.tSize.iHeight, ARM_2D_COLOUR_MASK_A8);
    make_root_tile(&m2, g_buf_mask2, tgt->tRegion.tSize.iWidth, tgt->tRegion.tSize.iHeight, ARM_2D_COLOUR_MASK_A8);
    fill_buf(g_buf_source, &r, 1);
    fill_buf(g_buf_target, &r, 2);
    fill_buf(g_buf_mask, &r, 3);
    fill_buf(g_buf_mask2, &r, 4);

#define C_COPY(F, T) arm_2dp_##F##_tile_copy_with_opacity_only(NULL, src, tgt, preg, ratio)
#define C_KEY(F, T) arm_2dp_##F##_tile_copy_with_colour_keying_and_opacity(NULL, src, tgt, preg, ratio, ((T){.tValue = key}))
#define C_MASKS(F, T) arm_2dp_##F##_tile_copy_with_masks_only(NULL, src, &m1, tgt, &m2, preg)
#define C_MASKS_X(F, T) arm_2dp_##F##_tile_copy_with_masks_and_x_mirror(NULL, src, &m1, tgt, &m2, preg)
#define C_MASKS_XY(F, T) arm_2dp_##F##_tile_copy_with_masks_and_xy_mirror(NULL, src, &m1, tgt, &m2, preg)
#define F_MASKS(F, T) arm_2dp_##F##_tile_fill_with_masks_only(NULL, src, &m1, tgt, &m2, preg)
#define F_MASKS_Y(F, T) arm_2dp_##F##_tile_fill_with_masks_and_y_mirror(NULL, src, &m1, tgt, &m2, preg)
#define C_SRCMASK(F, T) arm_2dp_##F##_tile_copy_with_src_mask_only(NULL, src, &m1, tgt, preg)
#define C_SRCMASK_XY(F, T) arm_2dp_##F##_tile_copy_with_src_mask_and_xy_mirror(NULL, src, &m1, tgt, preg)
#define F_SRCMASK(F, T) arm_2dp_##F##_tile_fill_with_src_mask_only(NULL, src, &m1, tgt, preg)
#define C_DESMASK(F, T) arm_2dp_##F##_tile_copy_with_des_mask_only(NULL, src, tgt, &m2, preg)
#define C_DESMASK_X(F, T) arm_2dp_##F##_tile_copy_with_des_mask_and_x_mirror(NULL, src, tgt, &m2, preg)

    switch (op) {
    case 0: BY_FMT(C_COPY); break;
    case 1: BY_FMT(C_KEY); break;
    case 2: BY_FMT(C_MASKS); break;
    case 3: BY_FMT(C_MASKS_X); break;
    case 4: BY_FMT(C_MASKS_XY); break;
    case 5: BY_FMT(F_MASKS); break;
    case 6: BY_FMT(F_MASKS_Y); break;
    case 7: BY_FMT(C_SRCMASK); break;
    case 8: BY_FMT(C_SRCMASK_XY); break;
    case 9: BY_FMT(F_SRCMASK); break;
    case 10: BY_FMT(C_DESMASK); break;
    default: BY_FMT(C_DESMASK_X); break;
    }
    FINISH();
    return 0;
}
