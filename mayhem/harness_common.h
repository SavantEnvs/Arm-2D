/* Shared helpers for the Arm-2D fuzz harnesses: turn fuzz bytes into tiles and regions. */
#ifndef MAYHEM_HARNESS_COMMON_H
#define MAYHEM_HARNESS_COMMON_H

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include "arm_2d.h"

#define MAXDIM 48

typedef struct {
    const uint8_t *p;
    size_t n;
} reader_t;

static inline uint8_t rd8(reader_t *r)
{
    if (r->n == 0) return 0;
    uint8_t v = *r->p++;
    r->n--;
    return v;
}
static inline uint16_t rd16(reader_t *r)
{
    uint16_t lo = rd8(r);
    return (uint16_t)(lo | ((uint16_t)rd8(r) << 8));
}

/* backing storage, 4 bytes per pixel is enough for every colour format */
static uint32_t g_buf_target[MAXDIM * MAXDIM];
static uint32_t g_buf_source[MAXDIM * MAXDIM];
static uint32_t g_buf_mask[MAXDIM * MAXDIM];
static uint32_t g_buf_mask2[MAXDIM * MAXDIM];

/* fill a buffer from the remaining fuzz bytes (cycled; zero when input is exhausted) */
static inline void fill_buf(uint32_t *buf, const reader_t *r, size_t salt)
{
    uint8_t *b = (uint8_t *)buf;
    size_t total = sizeof(g_buf_target);
    if (r->n == 0) {
        memset(b, 0, total);
        return;
    }
    for (size_t i = 0; i < total; i++) b[i] = r->p[(i + salt * 7) % r->n];
}

/* scheme: ARM_2D_COLOUR_GRAY8 / RGB565 / CCCN888 / MASK_A8 */
static inline void make_root_tile(arm_2d_tile_t *t, void *buf, int w, int h, uint8_t scheme)
{
    memset(t, 0, sizeof(*t));
    t->tInfo.bIsRoot = true;
    t->tInfo.bHasEnforcedColour = true;
    t->tInfo.tColourInfo.chScheme = scheme;
    t->tRegion.tSize.iWidth = (int16_t)w;
    t->tRegion.tSize.iHeight = (int16_t)h;
    t->pchBuffer = (uint8_t *)buf;
}

/* A tile of 1..MAXDIM size, optionally replaced by a clipped child tile of itself
 * (chosen by `mode`), so the clipping/child-tile paths are exercised too. */
static inline const arm_2d_tile_t *make_tile(arm_2d_tile_t *root, arm_2d_tile_t *child,
                                             void *buf, reader_t *r, uint8_t scheme)
{
    int w = 1 + rd8(r) % MAXDIM;
    int h = 1 + rd8(r) % MAXDIM;
    uint8_t mode = rd8(r);
    make_root_tile(root, buf, w, h, scheme);
    if (mode & 1) {
        arm_2d_region_t cr = {
            .tLocation = {(int16_t)((int8_t)rd8(r) % (MAXDIM / 2)), (int16_t)((int8_t)rd8(r) % (MAXDIM / 2))},
            .tSize = {(int16_t)(1 + rd8(r) % MAXDIM), (int16_t)(1 + rd8(r) % MAXDIM)},
        };
        arm_2d_tile_t *c = arm_2d_tile_generate_child(root, &cr, child, (mode & 2) != 0);
        if (c) return c;
    }
    return root;
}

static inline arm_2d_region_t rd_region(reader_t *r)
{
    arm_2d_region_t reg;
    reg.tLocation.iX = (int16_t)((int8_t)rd8(r));
    reg.tLocation.iY = (int16_t)((int8_t)rd8(r));
    reg.tSize.iWidth = (int16_t)(1 + rd8(r) % (MAXDIM * 2));
    reg.tSize.iHeight = (int16_t)(1 + rd8(r) % (MAXDIM * 2));
    return reg;
}

static inline void harness_init(void)
{
    arm_2d_init();
}

#define FINISH() do { arm_2d_op_wait_async(NULL); } while (0)

#endif
