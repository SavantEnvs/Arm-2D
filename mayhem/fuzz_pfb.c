/* Partial-Frame-Buffer helper: a small PFB config (fuzzed screen / PFB size / pool size / colour
 * format / scan policy) with a no-op display flush that reports completion immediately, and an
 * on-drawing callback that runs fuzz-chosen operations on every PFB tile. One input = one
 * frame (arm_2d_helper_pfb_task until it completes). Helper state is re-initialised per input. */
#include "harness_common.h"
#include "arm_2d_helper.h"

#define PFB_MAXW 32
#define PFB_MAXH 32
#define PFB_POOL 3

static struct {
    arm_2d_pfb_t tPFB;
    uint32_t tBuffer[PFB_MAXW * PFB_MAXH]; /* 4 bytes/pixel covers every format */
} s_tPFBs[PFB_POOL];

static arm_2d_helper_pfb_t s_tHelper;
static arm_2d_region_list_item_t s_tDirty[2];
static reader_t g_r;
static uint8_t g_scheme;
static arm_2d_filter_iir_blur_descriptor_t g_tBlur;
static arm_2d_region_t g_blur_region;
static uint8_t g_blur_deg;
static bool g_blur_used;
static bool g_blur_enabled;

static void flush_noop(void *pTarget, const arm_2d_pfb_t *ptPFB, bool bIsNewFrame)
{
    (void)pTarget; (void)ptPFB; (void)bIsNewFrame;
    arm_2d_helper_pfb_report_rendering_complete(&s_tHelper);
}

static arm_fsm_rt_t on_draw(void *pTarget, const arm_2d_tile_t *ptTile, bool bIsNewFrame)
{
    (void)pTarget; (void)bIsNewFrame;
    reader_t *r = &g_r;
    uint8_t sel = rd8(r);
    uint32_t colour = rd8(r) | (rd8(r) << 8) | (rd8(r) << 16);
    uint8_t chOpacity = rd8(r);
    arm_2d_region_t region = rd_region(r);
    arm_2d_tile_t mroot;
    make_root_tile(&mroot, g_buf_mask, 1 + rd8(r) % MAXDIM, 1 + rd8(r) % MAXDIM, ARM_2D_COLOUR_MASK_A8);
    fill_buf(g_buf_mask, r, 3);

    switch (sel % 4) {
    case 0:
    case 1: {
        const arm_2d_region_t *rg = (sel % 4) == 0 ? NULL : &region; /* whole PFB tile, or a region */
        if (g_scheme == ARM_2D_COLOUR_GRAY8) arm_2dp_c8bit_fill_colour(NULL, ptTile, rg, (uint8_t)colour);
        else if (g_scheme == ARM_2D_COLOUR_RGB565) arm_2dp_rgb16_fill_colour(NULL, ptTile, rg, (uint16_t)colour);
        else arm_2dp_rgb32_fill_colour(NULL, ptTile, rg, colour);
        break;
    }
    case 2:
        if (g_scheme == ARM_2D_COLOUR_GRAY8)
            arm_2dp_gray8_fill_colour_with_mask_and_opacity_only(NULL, ptTile, &region, &mroot,
                                                                 ((arm_2d_color_gray8_t){.tValue = colour}), chOpacity);
        else if (g_scheme == ARM_2D_COLOUR_RGB565)
            arm_2dp_rgb565_fill_colour_with_mask_and_opacity_only(NULL, ptTile, &region, &mroot,
                                                                  ((arm_2d_color_rgb565_t){.tValue = colour}), chOpacity);
        else
            arm_2dp_cccn888_fill_colour_with_mask_and_opacity_only(NULL, ptTile, &region, &mroot,
                                                                   ((arm_2d_color_cccn888_t){.tValue = colour}), chOpacity);
        break;
    case 3:
        if (g_scheme == ARM_2D_COLOUR_RGB565) arm_2dp_rgb565_filter_reverse_colour(NULL, ptTile, &region);
        else if (g_scheme == ARM_2D_COLOUR_CCCN888) arm_2dp_cccn888_filter_reverse_colour(NULL, ptTile, &region);
        break;
    default:
        break;
    }
    if (g_blur_enabled) {
        arm_2d_op_wait_async(NULL);
        /* IIR blur on the PFB tile (the case the library intends it for). It is stateful across the
         * PFBs of one frame: only the new-frame call stores the op info, target region and scratch
         * memory in the descriptor (arm_2dp_*_filter_iir_blur), so, as a real caller does, every
         * on-drawing call of the frame blurs, with a descriptor, region and degree fixed per frame
         * (per input); the descriptor is released after the frame. */
        g_blur_used = true;
        if (g_scheme == ARM_2D_COLOUR_GRAY8) arm_2dp_gray8_filter_iir_blur(&g_tBlur, ptTile, &g_blur_region, g_blur_deg);
        else if (g_scheme == ARM_2D_COLOUR_RGB565) arm_2dp_rgb565_filter_iir_blur(&g_tBlur, ptTile, &g_blur_region, g_blur_deg);
        else arm_2dp_cccn888_filter_iir_blur(&g_tBlur, ptTile, &g_blur_region, g_blur_deg);
    }
    arm_2d_op_wait_async(NULL);
    return arm_fsm_rt_cpl;
}

int LLVMFuzzerInitialize(int *argc, char ***argv)
{
    (void)argc; (void)argv;
    harness_init();
    return 0;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    if (size < 16) return -1;
    reader_t r = {data, size};
    uint8_t sel = rd8(&r);
    int fmt = sel % 3;
    g_scheme = fmt == 0 ? ARM_2D_COLOUR_GRAY8 : fmt == 1 ? ARM_2D_COLOUR_RGB565 : ARM_2D_COLOUR_CCCN888;
    int sw = 1 + rd8(&r) % 64, sh = 1 + rd8(&r) % 64;
    int pw = 1 + rd8(&r) % PFB_MAXW, ph = 1 + rd8(&r) % PFB_MAXH;
    int pool = 1 + rd8(&r) % PFB_POOL;
    bool dirty = rd8(&r) & 1;

    memset(s_tPFBs, 0, sizeof(s_tPFBs));
    arm_2d_helper_pfb_cfg_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.tDisplayArea.tSize.iWidth = (int16_t)sw;
    cfg.tDisplayArea.tSize.iHeight = (int16_t)sh;
    cfg.FrameBuffer.ptPFBs = (arm_2d_pfb_t *)s_tPFBs;
    cfg.FrameBuffer.tFrameSize.iWidth = (int16_t)pw;
    cfg.FrameBuffer.tFrameSize.iHeight = (int16_t)ph;
    cfg.FrameBuffer.wBufferSize = sizeof(s_tPFBs[0].tBuffer);
    cfg.FrameBuffer.u7ColourFormat = g_scheme;
    cfg.FrameBuffer.u8PFBNum = (uint8_t)pool;
    cfg.Dependency.evtOnLowLevelRendering.fnHandler = flush_noop;
    cfg.Dependency.evtOnDrawing.fnHandler = on_draw;
    if (arm_2d_helper_pfb_init(&s_tHelper, &cfg) < 0) return -1; /* library's own rejection of the config */

    memset(&g_tBlur, 0, sizeof(g_tBlur));
    g_blur_region = rd_region(&r);
    g_blur_deg = rd8(&r);
    g_blur_used = false;
    g_blur_enabled = rd8(&r) & 1;
    g_r = r;
    arm_2d_region_list_item_t *list = NULL;
    if (dirty) {
        memset(s_tDirty, 0, sizeof(s_tDirty));
        s_tDirty[0].tRegion = rd_region(&g_r);
        s_tDirty[0].ptNext = &s_tDirty[1];
        s_tDirty[1].tRegion = rd_region(&g_r);
        list = s_tDirty;
    }
    arm_fsm_rt_t rt;
    do {
        rt = arm_2d_helper_pfb_task(&s_tHelper, list);
    } while (rt != arm_fsm_rt_cpl && rt >= 0);
    arm_2d_op_wait_async(NULL);
    if (g_blur_used) {
        if (g_scheme == ARM_2D_COLOUR_GRAY8) arm_2dp_gray8_filter_iir_blur_depose(&g_tBlur);
        else if (g_scheme == ARM_2D_COLOUR_RGB565) arm_2dp_rgb565_filter_iir_blur_depose(&g_tBlur);
        else arm_2dp_cccn888_filter_iir_blur_depose(&g_tBlur);
    }
    return 0;
}
