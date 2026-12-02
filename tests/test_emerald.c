#include <stdlib.h>
#include <string.h>

#include "bag.h"
#include "block.h"
#include "blocktex.h"
#include "blocktex_internal.h"
#include "dropped.h"
#include "enchant.h"
#include "gamemode.h"
#include "item.h"
#include "mapcolor.h"
#include "mine.h"
#include "ores.h"
#include "picker.h"
#include "silk.h"
#include "terrain.h"
#include "test.h"
#include "tool.h"
#include "use.h"
#include "worldgen.h"
#include "xp.h"

/* vil- group: emerald ore. Made only deep in mountain stone (the band
 * ORE_EMERALD_MIN .. ORE_EMERALD_MAX, ORE_EMERALD_BURY blocks of ground
 * over it, mountain chunks only), needing an iron pickaxe or better,
 * dropping one emerald (itself to Silk Touch), drawn as the other ores are,
 * on the map and in the creative picker. */

#define SEED 2026u

static Chunk s_c;
static const GameRules k_survival = { GAMEMODE_SURVIVAL, DEATH_NORMAL };

static void looks(void)
{
    int x, y, f, solid = 0, green = 0, grey = 0, rgb[3], i, listed = 0;

    CHECK_EQ_INT(BLOCK_EMERALD_ORE, BLOCK_EMBERGLOW + 1); /* saved ids only grow at the end */
    CHECK_EQ_INT(BLOCK_EMERALD_ORE + 1, BLOCK_PUMPKIN_STEM); /* mel- stems follow it */
    CHECK_EQ_INT(block_solid(BLOCK_EMERALD_ORE) && block_opaque(BLOCK_EMERALD_ORE) && block_is_ore(BLOCK_EMERALD_ORE), 1);
    for (f = 0; f < FACE_COUNT; f++)
        CHECK_EQ_INT(block_face_tile(BLOCK_EMERALD_ORE, f), TILE_EMERALD_ORE);
    for (y = 0; y < 16; y++)
        for (x = 0; x < 16; x++) {
            uint32_t t = blocktex_spare_texel(TILE_EMERALD_ORE, x, y);
            int r = (int)((t >> 24) & 0xFF), g = (int)((t >> 16) & 0xFF), b = (int)((t >> 8) & 0xFF);

            solid += (t & 0xFF) == 0xFF;
            green += g > r + 60 && g > b + 40;
            grey += r > 90 && abs(r - g) < 24;
        }
    CHECK_EQ_INT(solid, 256);
    CHECK_EQ_INT(green >= 12 && green <= 80, 1); /* clumps of green ... */
    CHECK_EQ_INT(grey >= 140, 1);                /* ... on stone */
    map_block_rgb(BLOCK_EMERALD_ORE, rgb);
    CHECK_EQ_INT(rgb[0] == 100 && rgb[1] == 150 && rgb[2] == 115, 1);
    for (i = 0; i < picker_count(); i++)
        listed += picker_block(i) == BLOCK_EMERALD_ORE;
    CHECK_EQ_INT(listed, 1); /* the creative picker lists it once */
}

/* Breaking an ore at (3, 64, 0): how many of id dropped and of anything else. */
static int drops(int tool, int id, int *other)
{
    Dropped d;
    int k, n = 0;

    dropped_init(&d);
    *other = 0;
    use_broke(&d, &k_survival, SEED, 3, 64, 0, BLOCK_EMERALD_ORE, BLOCK_AIR, tool);
    for (k = 0; k < DROPPED_MAX; k++)
        if (d.d[k].live) {
            if (d.d[k].id == id)
                n += d.d[k].count;
            else
                *other += d.d[k].count;
        }
    return n;
}

static void mining(void)
{
    int other;

    CHECK_EQ_INT(tool_wants(BLOCK_EMERALD_ORE), TOOL_PICKAXE);
    CHECK_EQ_INT(tool_needed(BLOCK_EMERALD_ORE), 1);
    CHECK_EQ_INT(tool_tier_needed(BLOCK_EMERALD_ORE), tool_tier(ITEM_IRON_PICKAXE));
    CHECK_EQ_INT(tool_harvests(BLOCK_EMERALD_ORE, BLOCK_AIR), 0);
    CHECK_EQ_INT(tool_harvests(BLOCK_EMERALD_ORE, ITEM_WOOD_PICKAXE), 0);
    CHECK_EQ_INT(tool_harvests(BLOCK_EMERALD_ORE, ITEM_STONE_PICKAXE), 0); /* a stone one is too weak */
    CHECK_EQ_INT(tool_harvests(BLOCK_EMERALD_ORE, ITEM_IRON_PICKAXE), 1);
    CHECK_NEAR(mine_time(BLOCK_EMERALD_ORE), mine_time(BLOCK_DIAMOND_ORE), 1e-6);
    CHECK_EQ_INT(item_drop_of(BLOCK_EMERALD_ORE), ITEM_EMERALD);
    CHECK_EQ_INT(drops(ITEM_IRON_PICKAXE, ITEM_EMERALD, &other), 1);
    CHECK_EQ_INT(other, 0);
    CHECK_EQ_INT(drops(ITEM_STONE_PICKAXE, ITEM_EMERALD, &other) + other, 0); /* nothing to a weak one */
    CHECK_EQ_INT(drops(BLOCK_AIR, ITEM_EMERALD, &other) + other, 0);
    /* Silk Touch: the ore itself, one. */
    CHECK_EQ_INT(drops(ench_apply(ITEM_IRON_PICKAXE, ENCH_SILK_TOUCH, 1), BLOCK_EMERALD_ORE, &other), 1);
    CHECK_EQ_INT(other, 0);
    CHECK_EQ_INT(silk_drop_of(BLOCK_EMERALD_ORE), BLOCK_EMERALD_ORE);
    CHECK_EQ_INT(xp_for_block(BLOCK_EMERALD_ORE), XP_ORE_EMERALD);
}

/* A chunk of stone up to height top (air over it): how many emerald ores
 * ores_apply() makes over a square of chunks; *bad counts the ones out of
 * the band or with less than ORE_EMERALD_BURY blocks over them. */
static int generate(int top, int *bad)
{
    int cx, cz, x, y, z, n = 0;

    for (cz = -8; cz < 8; cz++)
        for (cx = -8; cx < 8; cx++) {
            chunk_clear(&s_c);
            for (y = 0; y <= top; y++)
                memset(s_c.blocks[y], BLOCK_STONE, sizeof s_c.blocks[y]);
            ores_apply(&s_c, SEED, cx, cz);
            for (y = 0; y < WORLD_HEIGHT; y++)
                for (z = 0; z < CHUNK_SIZE; z++)
                    for (x = 0; x < CHUNK_SIZE; x++)
                        if (s_c.blocks[y][z][x] == BLOCK_EMERALD_ORE) {
                            n++;
                            *bad += y < ORE_EMERALD_MIN || y > ORE_EMERALD_MAX || y + ORE_EMERALD_BURY > top;
                        }
        }
    return n;
}

static void placing(void)
{
    int bad = 0, n;

    /* A mountain (stone up to 105): some, only in the band and under ground. */
    n = generate(105, &bad);
    CHECK_EQ_INT(n >= 100 && n <= 1500, 1); /* rare: a few a chunk at most (256 chunks) */
    CHECK_EQ_INT(bad, 0);
    /* Stone only to 80 (hills, plains): none, though the deep stone is there. */
    CHECK_EQ_INT(generate(80, &bad), 0);
    /* The same each time. */
    CHECK_EQ_INT(generate(105, &bad), n);
    /* Stone to one short of ORE_EMERALD_PEAK: none; a little over it: some. */
    CHECK_EQ_INT(generate(ORE_EMERALD_PEAK - 1, &bad), 0);
    CHECK_EQ_INT(generate(ORE_EMERALD_PEAK + 6, &bad) > 0, 1);
    CHECK_EQ_INT(bad, 0);
}

/* The real world: mountain chunks (the ground at their middle 100 or more)
 * have some, in the band; plains chunks have none. */
static void in_the_world(void)
{
    int cx, cz, mount = 0, flat = 0, found = 0, bad = 0, stray = 0, x, y, z;

    for (cz = -60; cz < 60 && (mount < 24 || flat < 40); cz++)
        for (cx = -60; cx < 60 && (mount < 24 || flat < 40); cx++) {
            int h = terrain_height(SEED, cx * CHUNK_SIZE + 8, cz * CHUNK_SIZE + 8);
            bool m = h >= 100 && mount < 24, f = h <= 70 && flat < 40;

            if (!m && !f)
                continue;
            mount += m;
            flat += f;
            world_gen_chunk(&s_c, SEED, cx, cz);
            for (y = 1; y < WORLD_HEIGHT; y++)
                for (z = 0; z < CHUNK_SIZE; z++)
                    for (x = 0; x < CHUNK_SIZE; x++)
                        if (s_c.blocks[y][z][x] == BLOCK_EMERALD_ORE) {
                            found += m;
                            stray += f;
                            bad += y < ORE_EMERALD_MIN || y > ORE_EMERALD_MAX;
                        }
        }
    CHECK_EQ_INT(mount >= 12, 1);
    CHECK_EQ_INT(found > 0, 1);
    CHECK_EQ_INT(stray, 0);
    CHECK_EQ_INT(bad, 0);
}

void test_emerald(void)
{
    looks();
    mining();
    placing();
    in_the_world();
}
