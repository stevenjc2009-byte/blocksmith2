#include <stdlib.h>
#include <string.h>

#include "blocktex.h"
#include "test.h"
#include "texswizzle.h"
#include "water_anim.h"

/* Overnight 11-30: water. The moving water tiles (water_anim.h): which
 * picture shows when, that the pictures differ and loop, that the streaks
 * run down, and that an update writes only the two water tiles, in the
 * order the GPU reads. */

#define N (BLOCKTEX_SIZE * BLOCKTEX_SIZE)
#define T (BLOCKTEX_TILE * BLOCKTEX_TILE)

static uint32_t s_flat[N], s_tiled[N], s_want[N], s_frame[N];

static int ch(uint32_t c, int shift)
{
    return (int)((c >> shift) & 0xFF);
}

/* Bluest last, and see-through by the water's amount. */
static int is_water(uint32_t c)
{
    return ch(c, 8) > ch(c, 16) && ch(c, 16) > ch(c, 24) && (c & 0xFF) == BLOCKTEX_WATER_ALPHA;
}

/* How many texels of picture f and picture g differ (still: k 0, flowing: 1). */
static int differ(int k, int f, int g)
{
    int x, y, n = 0;

    for (y = 0; y < BLOCKTEX_TILE; y++)
        for (x = 0; x < BLOCKTEX_TILE; x++)
            n += k ? blocktex_water_flow_texel(f, x, y) != blocktex_water_flow_texel(g, x, y)
                   : blocktex_water_still_texel(f, x, y) != blocktex_water_still_texel(g, x, y);
    return n;
}

static void test_frame_time(void)
{
    CHECK_EQ_INT(water_anim_frame(0, WATER_STILL_FPS), 0);
    CHECK_EQ_INT(water_anim_frame(124, WATER_STILL_FPS), 0);
    CHECK_EQ_INT(water_anim_frame(125, WATER_STILL_FPS), 1);
    CHECK_EQ_INT(water_anim_frame(1999, WATER_STILL_FPS), 15);
    CHECK_EQ_INT(water_anim_frame(2000, WATER_STILL_FPS), 0); /* round again */
    CHECK_EQ_INT(water_anim_frame(62, WATER_FLOW_FPS), 0);
    CHECK_EQ_INT(water_anim_frame(63, WATER_FLOW_FPS), 1);
    CHECK_EQ_INT(water_anim_frame(1000, WATER_FLOW_FPS), 0);
    CHECK_EQ_INT(water_anim_frame(1500, WATER_FLOW_FPS), 8);
    /* Days into the game: no overflow, still in range and on time. */
    CHECK_EQ_INT(water_anim_frame(86400000ull * 40 + 375, WATER_STILL_FPS), 3);
    CHECK_EQ_INT(water_anim_frame(0xFFFFFFFFull * 1000, WATER_FLOW_FPS) >= 0, 1);
    CHECK_EQ_INT(water_anim_frame(1234, 0), 0);
    CHECK_EQ_INT(WATER_STILL_FPS < WATER_FLOW_FPS, 1); /* the still water calmer */
}

static void test_pictures(void)
{
    int k, f, x, y, bad = 0, same = 0;

    for (k = 0; k < 2; k++)
        for (f = 0; f < WATER_ANIM_FRAMES; f++) {
            int d = differ(k, f, f + 1);

            /* Each picture moves on from the last; the ripples not all at
             * once (the streaks move every row, grain and all). */
            bad += d < 8 || (k == 0 && d > T * 3 / 4);
            same += differ(k, f, f + WATER_ANIM_FRAMES) == 0; /* and it loops */
            for (y = 0; y < BLOCKTEX_TILE; y++)
                for (x = 0; x < BLOCKTEX_TILE; x++)
                    bad += !is_water(k ? blocktex_water_flow_texel(f, x, y)
                                       : blocktex_water_still_texel(f, x, y));
        }
    CHECK_EQ_INT(bad, 0);
    CHECK_EQ_INT(same, 2 * WATER_ANIM_FRAMES);
    CHECK_EQ_INT(differ(0, 0, 8) > 16, 1);
    CHECK_EQ_INT(differ(1, 0, 8) > 16, 1);

    /* The streaks run down: picture f + 1 is picture f a row lower. */
    bad = 0;
    for (f = 0; f < WATER_ANIM_FRAMES; f++)
        for (y = 0; y < BLOCKTEX_TILE; y++)
            for (x = 0; x < BLOCKTEX_TILE; x++)
                bad += blocktex_water_flow_texel(f + 1, x, (y + 1) % BLOCKTEX_TILE) !=
                       blocktex_water_flow_texel(f, x, y);
    CHECK_EQ_INT(bad, 0);
    /* Not the other way up. */
    CHECK_EQ_INT(blocktex_water_flow_texel(1, 3, 4) != blocktex_water_flow_texel(0, 3, 5) ||
                     blocktex_water_flow_texel(1, 7, 9) != blocktex_water_flow_texel(0, 7, 10),
                 1);

    /* Flowing water's tile is its own, lighter, picture. */
    {
        int still = 0, flow = 0;

        for (y = 0; y < BLOCKTEX_TILE; y++)
            for (x = 0; x < BLOCKTEX_TILE; x++) {
                still += ch(blocktex_water_still_texel(0, x, y), 8);
                flow += ch(blocktex_water_flow_texel(0, x, y), 8);
            }
        CHECK_EQ_INT(flow > still, 1);
    }
}

/* The atlas's picture 0 is the anim's picture 0, for both tiles. */
static void test_atlas(void)
{
    int k, x, y, bad = 0;

    blocktex_build(s_flat);
    for (k = 0; k < 2; k++) {
        int t = k ? TILE_WATER_FLOW : TILE_WATER;
        int tx = (t % BLOCKTEX_PER_ROW) * BLOCKTEX_TILE, ty = (t / BLOCKTEX_PER_ROW) * BLOCKTEX_TILE;

        for (y = 0; y < BLOCKTEX_TILE; y++)
            for (x = 0; x < BLOCKTEX_TILE; x++)
                bad += s_flat[(ty + y) * BLOCKTEX_SIZE + tx + x] !=
                       (k ? blocktex_water_flow_texel(0, x, y) : blocktex_water_still_texel(0, x, y));
    }
    CHECK_EQ_INT(bad, 0);
    CHECK_EQ_INT(TILE_WATER_FLOW < BLOCKTEX_PER_ROW * BLOCKTEX_PER_ROW, 1);
}

/* The flat atlas with both water tiles at pictures fs and ff (fxi-: lava
 * at fl), swizzled. */
static void want(int fs, int ff, int fl)
{
    int k, x, y;

    memcpy(s_frame, s_flat, sizeof s_frame);
    for (k = 0; k < 3; k++) {
        int t = k == 2 ? TILE_LAVA : k ? TILE_WATER_FLOW : TILE_WATER;
        int tx = (t % BLOCKTEX_PER_ROW) * BLOCKTEX_TILE, ty = (t / BLOCKTEX_PER_ROW) * BLOCKTEX_TILE;

        for (y = 0; y < BLOCKTEX_TILE; y++)
            for (x = 0; x < BLOCKTEX_TILE; x++)
                s_frame[(ty + y) * BLOCKTEX_SIZE + tx + x] =
                    k == 2 ? blocktex_lava_texel(fl, x, y)
                    : k    ? blocktex_water_flow_texel(ff, x, y)
                           : blocktex_water_still_texel(fs, x, y);
    }
    tex_swizzle(s_frame, s_want, BLOCKTEX_SIZE, BLOCKTEX_SIZE);
}

static void test_update(void)
{
    int k, half;

    blocktex_build(s_flat);
    tex_swizzle(s_flat, s_tiled, BLOCKTEX_SIZE, BLOCKTEX_SIZE);
    for (k = 0; k < 2; k++)
        for (half = 0; half < 2; half++) {
            int t = k ? TILE_WATER_FLOW : TILE_WATER;
            size_t at = water_anim_half_at(t, half);

            CHECK_EQ_INT((int)at, (int)tex_tiled_index((t % BLOCKTEX_PER_ROW) * BLOCKTEX_TILE,
                                                       (t / BLOCKTEX_PER_ROW) * BLOCKTEX_TILE +
                                                           half * 8,
                                                       BLOCKTEX_SIZE));
            CHECK_EQ_INT((int)(at % 64), 0); /* the start of one of the GPU's 8 x 8 blocks */
        }

    water_anim_reset();
    CHECK_EQ_INT(water_anim_update(s_tiled, 0), WATER_ANIM_STILL | WATER_ANIM_FLOW | WATER_ANIM_LAVA);
    CHECK_EQ_INT(memcmp(s_tiled, (want(0, 0, 0), s_want), sizeof s_want), 0);
    CHECK_EQ_INT(water_anim_update(s_tiled, 40), 0); /* the same pictures: nothing */

    CHECK_EQ_INT(water_anim_update(s_tiled, 70), WATER_ANIM_FLOW); /* flow 1, still 0 */
    want(0, 1, 0);
    CHECK_EQ_INT(memcmp(s_tiled, s_want, sizeof s_want), 0);

    CHECK_EQ_INT(water_anim_update(s_tiled, 1130), WATER_ANIM_STILL | WATER_ANIM_FLOW | WATER_ANIM_LAVA);
    want(9, 2, 1130 * LAVA_FPS / 1000); /* 1130 ms: still 9, flowing 18 round to 2 */
    CHECK_EQ_INT(memcmp(s_tiled, s_want, sizeof s_want), 0);

    /* After the texture is drawn again, both come back. */
    tex_swizzle(s_flat, s_tiled, BLOCKTEX_SIZE, BLOCKTEX_SIZE);
    water_anim_reset();
    CHECK_EQ_INT(water_anim_update(s_tiled, 1130), WATER_ANIM_STILL | WATER_ANIM_FLOW | WATER_ANIM_LAVA);
    CHECK_EQ_INT(memcmp(s_tiled, s_want, sizeof s_want), 0);
    water_anim_reset();
}

void test_water_anim(void)
{
    test_frame_time();
    test_pictures();
    test_atlas();
    test_update();
}
