/* Bit-pattern drawing (c8bit/rgb16/rgb32 draw_pattern, all copy modes) and colour-format
 * conversion / tile copy-to-format (arm_2d_conversion.c) between gray8/rgb565/cccn888/ccca8888. */
#include "harness_common.h"

int LLVMFuzzerInitialize(int *argc, char ***argv)
{
    (void)argc; (void)argv;
    harness_init();
    return 0;
}

static uint8_t scheme_of(int k)
{
    switch (k & 3) {
    case 0: return ARM_2D_COLOUR_GRAY8;
    case 1: return ARM_2D_COLOUR_RGB565;
    case 2: return ARM_2D_COLOUR_CCCN888;
    default: return ARM_2D_COLOUR_CCCA8888;
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    if (size < 24) return -1;
    reader_t r = {data, size};
    uint8_t sel = rd8(&r);
    int op = sel % 5;
    uint8_t ssrc = scheme_of(rd8(&r));
    uint8_t sdes = scheme_of(rd8(&r));
    uint32_t fg = rd8(&r) | (rd8(&r) << 8) | (rd8(&r) << 16) | ((uint32_t)rd8(&r) << 24);
    uint32_t bg = rd8(&r) | (rd8(&r) << 8) | (rd8(&r) << 16) | ((uint32_t)rd8(&r) << 24);
    /* wMode: only the modes arm_2d_draw.h documents (FILL and the mirror bits are "not support yet";
     * COMP_FG_COLOUR is only available together with NO_FG_COLOR). */
    uint8_t m = rd8(&r);
    uint32_t mode = ARM_2D_DRW_PATN_MODE_COPY;
    if (m & 1) mode |= ARM_2D_DRW_PATN_MODE_WITH_BG_COLOR;
    if (m & 2) {
        mode |= ARM_2D_DRW_PATN_MODE_NO_FG_COLOR;
        if (m & 4) mode |= ARM_2D_DRW_PATH_MODE_COMP_FG_COLOUR;
    }
    arm_2d_region_t region = rd_region(&r);

    arm_2d_tile_t troot, tchild, sroot, schild;
    const arm_2d_tile_t *des, *src;
    if (op <= 2) {
        /* draw_pattern: the pattern is a 1bpp-per-... bit tile; the colour width follows the target */
        uint8_t ts = op == 0 ? ARM_2D_COLOUR_GRAY8 : op == 1 ? ARM_2D_COLOUR_RGB565 : ARM_2D_COLOUR_CCCN888;
        des = make_tile(&troot, &tchild, g_buf_target, &r, ts);
        src = make_tile(&sroot, &schild, g_buf_source, &r, ARM_2D_COLOUR_1BIT);
    } else {
        des = make_tile(&troot, &tchild, g_buf_target, &r, sdes);
        src = make_tile(&sroot, &schild, g_buf_source, &r, ssrc);
    }
    fill_buf(g_buf_target, &r, 1);
    fill_buf(g_buf_source, &r, 2);

    switch (op) {
    case 0: arm_2dp_c8bit_draw_pattern(NULL, src, des, &region, mode, (uint8_t)fg, (uint8_t)bg); break;
    case 1: arm_2dp_rgb16_draw_pattern(NULL, src, des, &region, mode, (uint16_t)fg, (uint16_t)bg); break;
    case 2: arm_2dp_rgb32_draw_pattern(NULL, src, des, &region, mode, fg, bg); break;
    case 3:
        switch (sdes) {
        case ARM_2D_COLOUR_GRAY8: arm_2dp_convert_colour_to_gray8(NULL, src, des); break;
        case ARM_2D_COLOUR_RGB565: arm_2dp_convert_colour_to_rgb565(NULL, src, des); break;
        default: arm_2dp_convert_colour_to_cccn888(NULL, src, des); break;
        }
        break;
    default:
        switch (sdes) {
        case ARM_2D_COLOUR_GRAY8: arm_2dp_tile_copy_to_gray8(NULL, src, des, &region); break;
        case ARM_2D_COLOUR_RGB565: arm_2dp_tile_copy_to_rgb565(NULL, src, des, &region); break;
        default: arm_2dp_tile_copy_to_cccn888(NULL, src, des, &region); break;
        }
        break;
    }
    FINISH();
    return 0;
}
