#include <string.h>

#include "block.h"
#include "block_door.h"
#include "chunk.h"
#include "chunk_state.h"
#include "dungeon.h"
#include "loot.h"
#include "rail.h"
#include "terrain.h"
#include "test.h"
#include "test_world1.h"
#include "worldgen.h"

/* WORLD-2: mineshafts (dungeon.h; the rest of test_dungeon.c). */

#define SEED 77u
#define FAR 60
#define MID ((MINE_LO + MINE_HI) / 2)

static Chunk s_m, s_m2;
static TerrainColumn s_mcol[CHUNK_SIZE][CHUNK_SIZE];

static void stone(Chunk *c)
{
    int x, y, z;

    chunk_clear(c);
    for (y = 1; y <= 100; y++)
        for (z = 0; z < CHUNK_SIZE; z++)
            for (x = 0; x < CHUNK_SIZE; x++)
                c->blocks[y][z][x] = BLOCK_STONE;
    for (z = 0; z < CHUNK_SIZE; z++)
        for (x = 0; x < CHUNK_SIZE; x++)
            s_mcol[z][x].height = 100;
}

static int chests_mine(const Chunk *c)
{
    int x, y, z, n = 0;

    for (y = 0; y < WORLD_HEIGHT; y++)
        for (z = 0; z < CHUNK_SIZE; z++)
            for (x = 0; x < CHUNK_SIZE; x++)
                n += block_is_chest(c->blocks[y][z][x]) && loot_marked(chunk_state(c, x, y, z)) &&
                     (chunk_state(c, x, y, z) & LOOT_TABLE_MASK) == LOOT_MINE;
    return n;
}

/* A chunk (*cx, *cz) far off whose mineshaft runs these ways, nothing kept
 * out; its level. */
static int mine_chunk(int want, int *cx, int *cz)
{
    int ways, y;

    for (*cz = FAR; *cz < FAR + 200; (*cz)++)
        for (*cx = FAR; *cx < FAR + 8; (*cx)++)
            if ((y = mineshaft_level(SEED, *cx, *cz, &ways)) >= 0 && ways == want && test_dungeon_clear(*cx, *cz))
                return y;
    return -1;
}

static void mine_t_level(void)
{
    int rx, rz, n = 0, bad = 0, ways, y, i, j, w2;

    for (rz = -10; rz < 10; rz++)
        for (rx = -10; rx < 10; rx++) {
            y = mineshaft_level(SEED, rx * MINE_REGION, rz * MINE_REGION, &ways);
            if (y < 0)
                continue;
            n++;
            bad += y < MINE_MIN_Y || y >= MINE_MIN_Y + MINE_SPAN;
            for (j = 0; j < MINE_REGION; j++) /* one level all through its region, every chunk a way */
                for (i = 0; i < MINE_REGION; i++)
                    bad += mineshaft_level(SEED, rx * MINE_REGION + i, rz * MINE_REGION + j, &w2) != y || w2 == 0;
        }
    CHECK_EQ_INT(bad, 0);
    CHECK_EQ_INT(n >= 400 / MINE_ODDS / 2 && n <= 400 / MINE_ODDS * 2, 1);
}

static void mine_t_corridor(void)
{
    int cx, cz, y = mine_chunk(1, &cx, &cz), a, w, k, rails = 0, posts = 0, open = 0;

    CHECK_EQ_INT(y >= 0, 1);
    stone(&s_m);
    s_m.blocks[y][MID][6] = BLOCK_AIR; /* a cave under its floor */
    dungeon_apply(&s_m, SEED, cx, cz, s_mcol); /* (any dungeon too: the corridor is checked) */
    mineshaft_apply(&s_m, SEED, cx, cz, s_mcol);
    for (a = 0; a < CHUNK_SIZE; a++) {
        for (w = MINE_LO; w <= MINE_HI; w++)
            for (k = 1; k <= 3; k++) {
                int b = s_m.blocks[y + k][w][a];

                open += b == BLOCK_AIR || b == BLOCK_OAK_FENCE || b == BLOCK_PLANKS || b == BLOCK_COBWEB ||
                        block_is_rail(b) || block_is_chest(b);
            }
        rails += s_m.blocks[y + 1][MID][a] == BLOCK_RAIL + RAIL_X;
        if (a % MINE_FRAME == 0)
            posts += s_m.blocks[y + 1][MINE_LO][a] == BLOCK_OAK_FENCE && s_m.blocks[y + 2][MINE_HI][a] == BLOCK_OAK_FENCE &&
                     s_m.blocks[y + 3][MID][a] == BLOCK_PLANKS;
    }
    CHECK_EQ_INT(open, CHUNK_SIZE * 3 * 3);
    CHECK_EQ_INT(posts, CHUNK_SIZE / MINE_FRAME);
    CHECK_EQ_INT(rails >= CHUNK_SIZE / 3 && rails < CHUNK_SIZE, 1); /* about two in three */
    CHECK_EQ_INT(s_m.blocks[y + 2][MID][5], BLOCK_AIR);
    CHECK_EQ_INT(s_m.blocks[y][MID][6], BLOCK_PLANKS); /* bridged */
    CHECK_EQ_INT(s_m.blocks[y][MID][5], BLOCK_STONE);  /* its floor left */
    CHECK_EQ_INT(s_m.blocks[y + 4][MID][5], BLOCK_STONE);
    CHECK_EQ_INT(s_m.blocks[y + 2][MINE_LO - 1][5], BLOCK_STONE);
    CHECK_EQ_INT(s_m.blocks[y + 2][2][MID], BLOCK_STONE); /* no way along z here */
    /* The same again. */
    stone(&s_m2);
    s_m2.blocks[y][MID][6] = BLOCK_AIR;
    dungeon_apply(&s_m2, SEED, cx, cz, s_mcol);
    mineshaft_apply(&s_m2, SEED, cx, cz, s_mcol);
    CHECK_EQ_INT(memcmp(s_m.blocks, s_m2.blocks, sizeof s_m.blocks), 0);
    /* Water beside a slice: it and its neighbours left whole, the rest dug. */
    stone(&s_m);
    s_m.blocks[y + 2][MINE_LO - 1][5] = BLOCK_WATER;
    mineshaft_apply(&s_m, SEED, cx, cz, s_mcol);
    CHECK_EQ_INT(s_m.blocks[y + 2][MID][4] == BLOCK_STONE && s_m.blocks[y + 2][MID][5] == BLOCK_STONE &&
                 s_m.blocks[y + 2][MID][6] == BLOCK_STONE, 1);
    CHECK_EQ_INT(s_m.blocks[y + 2][MID][2], BLOCK_AIR);
    /* Water high in a slice's column (a lake over it): that slice and the
     * ones beside it left whole. */
    stone(&s_m);
    s_m.blocks[95][MID][9] = BLOCK_WATER;
    mineshaft_apply(&s_m, SEED, cx, cz, s_mcol);
    CHECK_EQ_INT(s_m.blocks[y + 2][MID][8] == BLOCK_STONE && s_m.blocks[y + 2][MID][9] == BLOCK_STONE &&
                 s_m.blocks[y + 2][MID][10] == BLOCK_STONE, 1);
    CHECK_EQ_INT(s_m.blocks[y + 2][MID][12], BLOCK_AIR);
    /* Sea-deep ground over a slice: left whole there and beside it. */
    stone(&s_m);
    s_mcol[MINE_HI][10].height = TERRAIN_SEA;
    mineshaft_apply(&s_m, SEED, cx, cz, s_mcol);
    CHECK_EQ_INT(s_m.blocks[y + 2][MID][9] == BLOCK_STONE && s_m.blocks[y + 2][MID][10] == BLOCK_STONE &&
                 s_m.blocks[y + 2][MID][11] == BLOCK_STONE, 1);
    CHECK_EQ_INT(s_m.blocks[y + 2][MID][12] != BLOCK_STONE, 1);
}

static void mine_t_meet(void)
{
    int cx, cz, y = mine_chunk(3, &cx, &cz), w, k, open = 0, i, chest_n = 0, ways;

    CHECK_EQ_INT(y >= 0, 1);
    stone(&s_m);
    mineshaft_apply(&s_m, SEED, cx, cz, s_mcol);
    for (w = MINE_LO; w <= MINE_HI; w++) /* where they cross: open, no frame */
        for (i = MINE_LO; i <= MINE_HI; i++)
            for (k = 1; k <= 3; k++)
                open += s_m.blocks[y + k][w][i] == BLOCK_AIR;
    CHECK_EQ_INT(open, 27);
    CHECK_EQ_INT(s_m.blocks[y + 2][2][MID] != BLOCK_STONE && s_m.blocks[y + 2][MID][2] != BLOCK_STONE, 1);
    /* Next door along x, in the region, its corridor along x meets this one. */
    if (mineshaft_level(SEED, cx + 1, cz, &ways) == y && (ways & 1) && (cx + 1) % MINE_REGION != 0 &&
        test_dungeon_clear(cx + 1, cz)) {
        stone(&s_m2);
        mineshaft_apply(&s_m2, SEED, cx + 1, cz, s_mcol);
        CHECK_EQ_INT(s_m.blocks[y + 2][MID][CHUNK_SIZE - 1] == BLOCK_AIR && s_m2.blocks[y + 2][MID][0] == BLOCK_AIR, 1);
    }
    /* Chests: one corridor in MINE_CHEST_ODDS or so, over many chunks. */
    for (i = 0; i < 400; i++) {
        int x = FAR + i % 20, z = FAR + i / 20;

        if (mineshaft_level(SEED, x, z, &ways) < 0)
            continue;
        stone(&s_m);
        mineshaft_apply(&s_m, SEED, x, z, s_mcol);
        chest_n += chests_mine(&s_m);
    }
    CHECK_EQ_INT(chest_n > 0, 1);
}

/* Made by the world: over a stretch of seed 2026's chunks, rooms with
 * their chests and corridors are there. */
static void mine_t_world(void)
{
    static Chunk c;
    int cx, cz, rooms = 0, shafts = 0, x, y, z, hx, hz, ways, my;

    for (cz = 40; cz < 52; cz++)
        for (cx = 40; cx < 52; cx++) {
            world_gen_chunk(&c, 2026u, cx, cz);
            if (dungeon_plan(2026u, cx, cz, &x, &y, &z, &hx, &hz) && c.blocks[y + 1][z][x] == BLOCK_AIR &&
                (c.blocks[y][z][x] == BLOCK_COBBLESTONE || c.blocks[y][z][x] == BLOCK_MOSSY_COBBLESTONE))
                rooms++;
            my = mineshaft_level(2026u, cx, cz, &ways);
            if (my >= 0 && (ways & 1) && c.blocks[my + 2][MID][1] == BLOCK_AIR && c.blocks[my + 3][MID][0] == BLOCK_PLANKS)
                shafts++;
        }
    CHECK_EQ_INT(rooms > 0, 1);
    CHECK_EQ_INT(shafts > 0, 1);
}

void test_dungeon_mine(void)
{
    mine_t_level();
    mine_t_corridor();
    mine_t_meet();
    mine_t_world();
}
