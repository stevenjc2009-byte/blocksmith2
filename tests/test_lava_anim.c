#include <string.h>

#include "blocktex.h"
#include "test.h"
#include "texswizzle.h"
#include "water_anim.h"

/* fxi-: lava moves as water does (water_anim.h), slower: its pictures
 * differ and loop, stay lava-coloured, picture 0 is the atlas's, and an
 * update writes its tile when its picture changes. */

#define N (BLOCKTEX_SIZE * BLOCKTEX_SIZE)

static uint32_t s_flat[N], s_tiled[N];

static int ch(uint32_t c, int shift)
{
    return (int)((c >> shift) & 0xFF);
}

static int differ(int f, int g)
{
    int x, y, n = 0;

    for (y = 0; y < BLOCKTEX_TILE; y++)
        for (x = 0; x < BLOCKTEX_TILE; x++)
            n += blocktex_lava_texel(f, x, y) != blocktex_lava_texel(g, x, y);
    return n;
}

static void test_pictures(void)
{
    int f, x, y, bad = 0, same = 0;

    for (f = 0; f < WATER_ANIM_FRAMES; f++) {
        bad += differ(f, f + 1) < 8;                     /* each picture moves on */
        same += differ(f, f + WATER_ANIM_FRAMES) == 0;  /* and it loops */
        for (y = 0; y < BLOCKTEX_TILE; y++)
            for (x = 0; x < BLOCKTEX_TILE; x++) {
                uint32_t c = blocktex_lava_texel(f, x, y);

                /* Red over green over blue, solid. */
                bad += !(ch(c, 24) > ch(c, 16) && ch(c, 16) >= ch(c, 8) && (c & 0xFF) == 0xFF);
            }
    }
    CHECK_EQ_INT(bad, 0);
    CHECK_EQ_INT(same, WATER_ANIM_FRAMES);
    CHECK_EQ_INT(LAVA_FPS < WATER_STILL_FPS, 1); /* slower than the calmest water */
    CHECK_EQ_INT(water_anim_frame(1000 / LAVA_FPS - 1, LAVA_FPS), 0);
    CHECK_EQ_INT(water_anim_frame(1000 / LAVA_FPS, LAVA_FPS), 1);
}

/* The atlas's lava is picture 0. */
static void test_atlas(void)
{
    int tx = (TILE_LAVA % BLOCKTEX_PER_ROW) * BLOCKTEX_TILE;
    int ty = (TILE_LAVA / BLOCKTEX_PER_ROW) * BLOCKTEX_TILE;
    int x, y, bad = 0;

    blocktex_build(s_flat);
    for (y = 0; y < BLOCKTEX_TILE; y++)
        for (x = 0; x < BLOCKTEX_TILE; x++)
            bad += s_flat[(ty + y) * BLOCKTEX_SIZE + tx + x] != blocktex_lava_texel(0, x, y);
    CHECK_EQ_INT(bad, 0);
}

/* An update writes lava's tile, as picture f, when its picture changes. */
static int lava_shows(int f)
{
    uint32_t flat[BLOCKTEX_TILE * BLOCKTEX_TILE], want[BLOCKTEX_TILE * BLOCKTEX_TILE];
    int x, y;

    for (y = 0; y < BLOCKTEX_TILE; y++)
        for (x = 0; x < BLOCKTEX_TILE; x++)
            flat[y * BLOCKTEX_TILE + x] = blocktex_lava_texel(f, x, y);
    tex_swizzle(flat, want, BLOCKTEX_TILE, BLOCKTEX_TILE);
    return memcmp(s_tiled + water_anim_half_at(TILE_LAVA, 0), want,
                  WATER_ANIM_HALF * sizeof *want) == 0 &&
           memcmp(s_tiled + water_anim_half_at(TILE_LAVA, 1), want + WATER_ANIM_HALF,
                  WATER_ANIM_HALF * sizeof *want) == 0;
}

static void test_update(void)
{
    int ms = 1000 / LAVA_FPS;

    blocktex_build(s_flat);
    tex_swizzle(s_flat, s_tiled, BLOCKTEX_SIZE, BLOCKTEX_SIZE);
    water_anim_reset();
    CHECK_EQ_INT(water_anim_update(s_tiled, 0) & WATER_ANIM_LAVA, WATER_ANIM_LAVA);
    CHECK_EQ_INT(lava_shows(0), 1);
    CHECK_EQ_INT(water_anim_update(s_tiled, ms - 1) & WATER_ANIM_LAVA, 0); /* not yet */
    CHECK_EQ_INT(water_anim_update(s_tiled, ms) & WATER_ANIM_LAVA, WATER_ANIM_LAVA);
    CHECK_EQ_INT(lava_shows(1), 1);
    CHECK_EQ_INT(lava_shows(0), 0);
    water_anim_reset();
}

void test_lava_anim(void)
{
    test_pictures();
    test_atlas();
    test_update();
}
