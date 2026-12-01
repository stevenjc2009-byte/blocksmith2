#include <stdbool.h>
#include <string.h>

#include "texswizzle.h"
#include "water_anim.h"

/* Overnight 11-30: water (water_anim.h). */

#define TEXELS (BLOCKTEX_TILE * BLOCKTEX_TILE)

/* Every picture of the two tiles, in the GPU's order for a lone tile
 * (tex_swizzle() of a 16 x 16 picture): its first WATER_ANIM_HALF texels
 * are the top run, the rest the bottom one. */
#define TILES 3 /* fxi-: still water, flowing water, lava */

static uint32_t s_frames[TILES][WATER_ANIM_FRAMES][TEXELS];
static bool s_made;
static int s_shown[TILES] = { -1, -1, -1 }; /* the picture each tile shows; -1 not known */

static const int k_tile[TILES] = { TILE_WATER, TILE_WATER_FLOW, TILE_LAVA };
static const int k_fps[TILES] = { WATER_STILL_FPS, WATER_FLOW_FPS, LAVA_FPS };

static void make_frames(void)
{
    uint32_t flat[TEXELS];
    int k, f, x, y;

    for (k = 0; k < TILES; k++)
        for (f = 0; f < WATER_ANIM_FRAMES; f++) {
            for (y = 0; y < BLOCKTEX_TILE; y++)
                for (x = 0; x < BLOCKTEX_TILE; x++)
                    flat[y * BLOCKTEX_TILE + x] = k == 2 ? blocktex_lava_texel(f, x, y)
                                                  : k    ? blocktex_water_flow_texel(f, x, y)
                                                         : blocktex_water_still_texel(f, x, y);
            tex_swizzle(flat, s_frames[k][f], BLOCKTEX_TILE, BLOCKTEX_TILE);
        }
    s_made = true;
}

int water_anim_frame(uint64_t ms, int fps)
{
    return (int)((ms * (uint64_t)(fps > 0 ? fps : 0) / 1000u) % WATER_ANIM_FRAMES);
}

size_t water_anim_half_at(int tile, int half)
{
    int left = (tile % BLOCKTEX_PER_ROW) * BLOCKTEX_TILE;
    int top = (tile / BLOCKTEX_PER_ROW) * BLOCKTEX_TILE + (half ? 8 : 0);

    return tex_tiled_index(left, top, BLOCKTEX_SIZE);
}

int water_anim_update(uint32_t *tiled, uint64_t ms)
{
    int k, f, wrote = 0;

    if (!s_made)
        make_frames();
    for (k = 0; k < TILES; k++) {
        f = water_anim_frame(ms, k_fps[k]);
        if (f == s_shown[k])
            continue;
        memcpy(tiled + water_anim_half_at(k_tile[k], 0), s_frames[k][f],
               WATER_ANIM_HALF * sizeof *tiled);
        memcpy(tiled + water_anim_half_at(k_tile[k], 1), s_frames[k][f] + WATER_ANIM_HALF,
               WATER_ANIM_HALF * sizeof *tiled);
        s_shown[k] = f;
        wrote |= 1 << k; /* WATER_ANIM_STILL, _FLOW, _LAVA */
    }
    return wrote;
}

void water_anim_reset(void)
{
    s_shown[0] = s_shown[1] = s_shown[2] = -1;
}
