#include <string.h>

#include "block.h"
#include "cane.h"
#include "chunk.h"
#include "dungeon.h"
#include "ruins.h"
#include "structure.h"
#include "test.h"
#include "worldgen.h"

/* itm- group: the world's generator puts sugar cane 1 to CANE_MAX high on
 * grass, dirt or sand beside water (trees_cane.c), and a few cobwebs in
 * caves, under a roof against a wall (caves_webs.c), and in the inside
 * corners of land ruins' walls (ruins.c). The same every time for a seed.
 * A mineshaft's webs (mineshaft.c) keep the caves' rule but are not
 * counted in the caves' sparing cap. */

#define SIDE 10 /* chunks across the generated square; the checked ones are inside its edge */
#define LO (-5)

static Chunk s_ch[SIDE][SIDE];
static Chunk s_again;
static uint8_t s_cells[WORLD_HEIGHT * 24 * 24];

static int at(int x, int y, int z)
{
    int cx = (x >> 4) - LO, cz = (z >> 4) - LO;

    if (y < 0 || y >= WORLD_HEIGHT || cx < 0 || cx >= SIDE || cz < 0 || cz >= SIDE)
        return BLOCK_AIR;
    return s_ch[cz][cx].blocks[y][z & 15][x & 15];
}

/* WORLD-2: is the web at (x, y, z) in a mineshaft corridor's roof? */
static bool mine_web(uint32_t seed, int x, int y, int z)
{
    int ways, lv = mineshaft_level(seed, x >> 4, z >> 4, &ways), lx = x & 15, lz = z & 15;

    return lv >= 0 && y == lv + 3 &&
           (((ways & 1) && (lz == MINE_LO || lz == MINE_HI)) || ((ways & 2) && (lx == MINE_LO || lx == MINE_HI)));
}

static bool wet_beside(int x, int y, int z)
{
    return block_is_water(at(x + 1, y, z)) || block_is_water(at(x - 1, y, z)) ||
           block_is_water(at(x, y, z + 1)) || block_is_water(at(x, y, z - 1));
}

/* Checks the cane and cobwebs of the square's inside chunks; adds to the counts. */
static void check_square(uint32_t seed, int *stalks, int *webs, int *bad_cane, int *bad_web, int *tall)
{
    int cx, cz, x, y, z;

    for (cz = 0; cz < SIDE; cz++)
        for (cx = 0; cx < SIDE; cx++)
            world_gen_chunk(&s_ch[cz][cx], seed, cx + LO, cz + LO);
    for (z = (LO + 1) * 16; z < (LO + SIDE - 1) * 16; z++)
        for (x = (LO + 1) * 16; x < (LO + SIDE - 1) * 16; x++)
            for (y = 1; y < WORLD_HEIGHT - 1; y++) {
                int b = at(x, y, z), under = at(x, y - 1, z);

                if (b == BLOCK_SUGAR_CANE && under != BLOCK_SUGAR_CANE) {
                    int n = 0;

                    while (at(x, y + n, z) == BLOCK_SUGAR_CANE)
                        n++;
                    ++*stalks;
                    *tall += n > CANE_MAX;
                    *bad_cane += !((under == BLOCK_GRASS || under == BLOCK_DIRT || under == BLOCK_SAND) &&
                                   wet_beside(x, y - 1, z));
                }
                if (b == BLOCK_COBWEB) {
                    bool cave = block_opaque(at(x, y + 1, z)) &&
                                (block_opaque(at(x + 1, y, z)) || block_opaque(at(x - 1, y, z)) ||
                                 block_opaque(at(x, y, z + 1)) || block_opaque(at(x, y, z - 1)));
                    bool corner = block_solid(under) &&
                                  (block_solid(at(x + 1, y, z)) || block_solid(at(x - 1, y, z))) &&
                                  (block_solid(at(x, y, z + 1)) || block_solid(at(x, y, z - 1)));

                    *webs += !mine_web(seed, x, y, z);
                    *bad_web += !cave && !corner;
                }
            }
}

static bool is_stone(int b)
{
    return b == BLOCK_COBBLESTONE || b == BLOCK_MOSSY_COBBLESTONE;
}

/* Land ruins on an empty canvas: a cobweb only in an inside corner of
 * two walls, on the ground (a column with no wall of its own). */
static void check_ruins(uint32_t seed, int *webs, int *bad)
{
    int rx, rz;

    for (rz = -4; rz < 4; rz++)
        for (rx = -4; rx < 4; rx++) {
            RuinPlan p;
            StructCanvas cv;
            int lx, lz, y;

            if (!ruin_plan(seed, rx, rz, &p) || p.sea)
                continue;
            memset(s_cells, BLOCK_AIR, sizeof s_cells);
            cv.cells = s_cells;
            cv.x0 = p.x0 - 1;
            cv.z0 = p.z0 - 1;
            cv.w = cv.d = 24;
            ruin_apply(&cv, &p);
            for (lz = -1; lz <= p.depth; lz++)
                for (lx = -1; lx <= p.width; lx++)
                    for (y = 0; y < WORLD_HEIGHT; y++) {
                        int x = p.x0 + lx, z = p.z0 + lz, gh;

                        if (structure_canvas_get(&cv, x, y, z) != BLOCK_COBWEB)
                            continue;
                        ++*webs;
                        gh = lx >= 0 && lx < p.width && lz >= 0 && lz < p.depth ? p.gh[lz * p.width + lx] : -9;
                        *bad += gh < 0 || y != gh + 1 || ruin_column_cap(&p, lx, lz) != 0 ||
                                !(is_stone(structure_canvas_get(&cv, x + 1, y, z)) ||
                                  is_stone(structure_canvas_get(&cv, x - 1, y, z))) ||
                                !(is_stone(structure_canvas_get(&cv, x, y, z + 1)) ||
                                  is_stone(structure_canvas_get(&cv, x, y, z - 1)));
                    }
        }
}

void test_itm_gen(void)
{
    static const uint32_t seeds[3] = { 2026u, 12345u, 7u };
    int s, stalks = 0, webs = 0, bad_cane = 0, bad_web = 0, tall = 0, ruin_webs = 0, ruin_bad = 0;

    for (s = 0; s < 3; s++) {
        check_square(seeds[s], &stalks, &webs, &bad_cane, &bad_web, &tall);
        check_ruins(seeds[s], &ruin_webs, &ruin_bad);
    }
    CHECK_EQ_INT(bad_cane, 0);
    CHECK_EQ_INT(tall, 0);
    CHECK_EQ_INT(stalks > 0, 1);
    CHECK_EQ_INT(bad_web, 0);
    CHECK_EQ_INT(webs > 0, 1);
    CHECK_EQ_INT(webs <= 3 * (SIDE - 2) * (SIDE - 2), 1); /* sparing: at most one a chunk on average */
    CHECK_EQ_INT(ruin_bad, 0);
    CHECK_EQ_INT(ruin_webs > 0, 1);
    /* The same chunk again: the same blocks. */
    world_gen_chunk(&s_again, 7u, LO + 4, LO + 4); /* the last seed's */
    CHECK_EQ_INT(memcmp(&s_again, &s_ch[4][4], sizeof s_again), 0);
}
