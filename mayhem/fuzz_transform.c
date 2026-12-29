/* Tile rotation/scaling (with and without opacity, anti-aliased paths) on gray8,
 * rgb565 and cccn888 tiles. */
#include "harness_common.h"

int LLVMFuzzerInitialize(int *argc, char ***argv)
{
    (void)argc; (void)argv;
    harness_init();
    return 0;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    if (size < 24) return -1;
    reader_t r = {data, size};
    uint8_t sel = rd8(&r);
    int fmt = sel % 3;
    int opac = (sel / 3) & 1;
    uint8_t scheme = fmt == 0 ? ARM_2D_COLOUR_GRAY8 : fmt == 1 ? ARM_2D_COLOUR_RGB565 : ARM_2D_COLOUR_CCCN888;
    uint8_t chOpacity = rd8(&r);
    /* angle in [-2pi, 2pi], scale in (0, 4] */
    float angle = ((int16_t)rd16(&r) / 32768.0f) * 6.2831853f;
    float scale = (1 + rd16(&r) % 1024) / 256.0f;
    arm_2d_location_t centre = {(int16_t)((int8_t)rd8(&r)), (int16_t)((int8_t)rd8(&r))};
    arm_2d_region_t region = rd_region(&r);
    int use_region = rd8(&r) & 1;
    const arm_2d_region_t *preg = use_region ? &region : NULL;

    arm_2d_tile_t sroot, schild, troot, tchild;
    const arm_2d_tile_t *src = make_tile(&sroot, &schild, g_buf_source, &r, scheme);
    const arm_2d_tile_t *tgt = make_tile(&troot, &tchild, g_buf_target, &r, scheme);
    fill_buf(g_buf_source, &r, 1);
    fill_buf(g_buf_target, &r, 2);

#define XFORM(F)                                                                                   \
    do {                                                                                           \
        if (opac)                                                                                  \
            arm_2d_##F##_tile_transform_only_with_opacity(src, tgt, preg, centre, angle, scale,    \
                                                          chOpacity);                              \
        else                                                                                       \
            arm_2d_##F##_tile_transform_only(src, tgt, preg, centre, angle, scale);                \
    } while (0)
    switch (fmt) {
    case 0: XFORM(gray8); break;
    case 1: XFORM(rgb565); break;
    default: XFORM(cccn888); break;
    }
    FINISH();
    return 0;
}
