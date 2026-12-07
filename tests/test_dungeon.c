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
#include "world.h"
#include "worldgen.h"

/* WORLD-2: dungeons and mineshafts (dungeon.h): where they come, a room's
 * walls, inside, way in and chests, given up by water or near the ground;
 * a corridor's air, supports, rails, bridge, chest, left whole by water,
 * meeting its neighbour's and the other way's; both made by the world. */

#define SEED 77u
#define FAR 60 /* chunks from the spawn */

static Chunk s_c, s_c2;
static TerrainColumn s_col[CHUNK_SIZE][CHUNK_SIZE];

/* s_c all stone to y 100, its columns' ground at 100. */
static void stone(Chunk *c)
{
    int x, y, z;

    chunk_clear(c);
    for (y = 1; y <= 100; y++)
        for (z = 0; z < CHUNK_SIZE; z++)
            for (x = 0; x < CHUNK_SIZE; x++)
                c->blocks[y][z][x] = BLOCK_STONE;
    memset(s_col, 0, sizeof s_col);
    for (z = 0; z < CHUNK_SIZE; z++)
        for (x = 0; x < CHUNK_SIZE; x++)
            s_col[z][x].height = 100;
}

static int chests(const Chunk *c, int table)
{
    int x, y, z, n = 0;

    for (y = 0; y < WORLD_HEIGHT; y++)
        for (z = 0; z < CHUNK_SIZE; z++)
            for (x = 0; x < CHUNK_SIZE; x++)
                if (block_is_chest(c->blocks[y][z][x]) && loot_marked(chunk_state(c, x, y, z)) &&
                    (chunk_state(c, x, y, z) & LOOT_TABLE_MASK) == table)
                    n++;
    return n;
}

/* Is no column of chunk (cx, cz), all stone, kept out (no sea or river
 * past its sides, no village or ruin)? */
bool test_dungeon_clear(int cx, int cz)
{
    static Chunk c;
    static TerrainColumn col[CHUNK_SIZE][CHUNK_SIZE];
    bool keep[CHUNK_SIZE][CHUNK_SIZE];
    int x, y, z;

    chunk_clear(&c);
    for (y = 1; y <= 100; y++)
        for (z = 0; z < CHUNK_SIZE; z++)
            for (x = 0; x < CHUNK_SIZE; x++)
                c.blocks[y][z][x] = BLOCK_STONE;
    for (z = 0; z < CHUNK_SIZE; z++)
        for (x = 0; x < CHUNK_SIZE; x++)
            col[z][x].height = 100;
    dungeon_keep_out(&c, SEED, cx, cz, col, keep);
    for (z = 0; z < CHUNK_SIZE; z++)
        for (x = 0; x < CHUNK_SIZE; x++)
            if (keep[z][x])
                return false;
    return true;
}

/* The first chunk (*cx, FAR) from FAR on with a dungeon try, nothing kept out. */
static void dungeon_chunk(int *cx, int *x, int *y, int *z, int *hx, int *hz)
{
    for (*cx = FAR; !dungeon_plan(SEED, *cx, FAR, x, y, z, hx, hz) || !test_dungeon_clear(*cx, FAR); (*cx)++)
        ;
}

static bool cobble(int b)
{
    return b == BLOCK_COBBLESTONE || b == BLOCK_MOSSY_COBBLESTONE;
}

static void dungeon_t_plan(void)
{
    int cx, cz, n = 0, bad = 0, x, y, z, hx, hz;

    for (cz = -20; cz < 20; cz++)
        for (cx = -20; cx < 20; cx++)
            if (dungeon_plan(SEED, cx, cz, &x, &y, &z, &hx, &hz)) {
                n++;
                bad += x - hx - 1 < 0 || x + hx + 1 >= CHUNK_SIZE || z - hz - 1 < 0 || z + hz + 1 >= CHUNK_SIZE ||
                       y < DUNGEON_MIN_Y || y >= DUNGEON_MIN_Y + DUNGEON_SPAN || hx < 2 || hx > 3 || hz < 2 || hz > 3;
            }
    CHECK_EQ_INT(bad, 0); /* wholly in its chunk, at its depths */
    CHECK_EQ_INT(n >= 1600 / DUNGEON_ODDS / 2 && n <= 1600 / DUNGEON_ODDS * 2, 1);
}

static void dungeon_t_room(void)
{
    int cx, x, y, z, hx, hz, i, j, k, walls = 0, mossy = 0, air = 0, n;

    dungeon_chunk(&cx, &x, &y, &z, &hx, &hz);
    stone(&s_c);
    s_c.blocks[y + 1][z][x - hx - 1] = BLOCK_AIR; /* a cave's cell in its wall */
    dungeon_apply(&s_c, SEED, cx, FAR, s_col);
    for (j = z - hz; j <= z + hz; j++)
        for (i = x - hx; i <= x + hx; i++)
            for (k = y + 1; k <= y + DUNGEON_HIGH; k++)
                air += s_c.blocks[k][j][i] == BLOCK_AIR || block_is_chest(s_c.blocks[k][j][i]);
    CHECK_EQ_INT(air, (2 * hx + 1) * (2 * hz + 1) * DUNGEON_HIGH);
    for (j = z - hz - 1; j <= z + hz + 1; j++)
        for (i = x - hx - 1; i <= x + hx + 1; i++) {
            walls += cobble(s_c.blocks[y][j][i]) + cobble(s_c.blocks[y + DUNGEON_HIGH + 1][j][i]);
            mossy += s_c.blocks[y][j][i] == BLOCK_MOSSY_COBBLESTONE;
        }
    CHECK_EQ_INT(walls, 2 * (2 * hx + 3) * (2 * hz + 3)); /* floor and roof */
    CHECK_EQ_INT(mossy > 0 && mossy < (2 * hx + 3) * (2 * hz + 3), 1);
    CHECK_EQ_INT(cobble(s_c.blocks[y + 2][z][x + hx + 1]), 1);
    CHECK_EQ_INT(s_c.blocks[y + 1][z][x - hx - 1], BLOCK_AIR); /* the way in left open */
    CHECK_EQ_INT(s_c.blocks[y + 2][z][x + hx + 2] == BLOCK_STONE || x + hx + 2 >= CHUNK_SIZE, 1);
    n = chests(&s_c, LOOT_DUNGEON);
    CHECK_EQ_INT(n >= 1 && n <= 2, 1);
    /* The same again from the same seed. */
    stone(&s_c2);
    s_c2.blocks[y + 1][z][x - hx - 1] = BLOCK_AIR;
    dungeon_apply(&s_c2, SEED, cx, FAR, s_col);
    CHECK_EQ_INT(memcmp(s_c.blocks, s_c2.blocks, sizeof s_c.blocks), 0);
    /* Water in the way: none. */
    stone(&s_c);
    s_c.blocks[y + 2][z][x] = BLOCK_WATER;
    memcpy(&s_c2, &s_c, sizeof s_c);
    dungeon_apply(&s_c, SEED, cx, FAR, s_col);
    CHECK_EQ_INT(memcmp(s_c.blocks, s_c2.blocks, sizeof s_c.blocks), 0);
    /* Lava under its floor's corner: none. */
    stone(&s_c);
    s_c.blocks[y][z + hz + 1][x + hx + 1] = BLOCK_LAVA;
    memcpy(&s_c2, &s_c, sizeof s_c);
    dungeon_apply(&s_c, SEED, cx, FAR, s_col);
    CHECK_EQ_INT(memcmp(s_c.blocks, s_c2.blocks, sizeof s_c.blocks), 0);
    /* Water high in a wall's column (a lake over it): none. */
    stone(&s_c);
    s_c.blocks[95][z][x - hx - 1] = BLOCK_WATER;
    memcpy(&s_c2, &s_c, sizeof s_c);
    dungeon_apply(&s_c, SEED, cx, FAR, s_col);
    CHECK_EQ_INT(memcmp(s_c.blocks, s_c2.blocks, sizeof s_c.blocks), 0);
    /* Water in the column beside a wall: none (the caves' rule). */
    stone(&s_c);
    s_c.blocks[95][z][x + hx + 2 < CHUNK_SIZE ? x + hx + 2 : x - hx - 2] = BLOCK_WATER;
    memcpy(&s_c2, &s_c, sizeof s_c);
    dungeon_apply(&s_c, SEED, cx, FAR, s_col);
    CHECK_EQ_INT(memcmp(s_c.blocks, s_c2.blocks, sizeof s_c.blocks), 0);
    /* Sea-deep ground over a wall (TERRAIN_SEA, so the ground is near too): none. */
    stone(&s_c);
    s_col[z][x - hx - 1].height = TERRAIN_SEA;
    memcpy(&s_c2, &s_c, sizeof s_c);
    dungeon_apply(&s_c, SEED, cx, FAR, s_col);
    CHECK_EQ_INT(memcmp(s_c.blocks, s_c2.blocks, sizeof s_c.blocks), 0);
    s_col[z][x - hx - 1].height = TERRAIN_SEA + 1; /* just over the sea */
    dungeon_apply(&s_c, SEED, cx, FAR, s_col);
    CHECK_EQ_INT(s_c.blocks[y + 1][z][x], BLOCK_AIR);
}

int test_dungeon_unshape(World *w, int lo, int hi)
{
    int x, y, z, n = 0;

    for (z = lo; z < hi; z++)
        for (x = lo; x < hi; x++)
            for (y = 0; y < WORLD_HEIGHT; y++) {
                int b = world_get(w, x, y, z);

                if (b == BLOCK_OAK_FENCE || block_is_rail(b) || block_is_chest(b)) {
                    world_set(w, x, y, z, BLOCK_AIR);
                    n++;
                }
            }
    return n;
}

/* Sea or river ground just past a chunk's side keeps out the columns
 * along that side, over a stretch of chunks. */
static void dungeon_t_edge(void)
{
    static const unsigned k_all[4] = { 0xFFFFu, 0xFFFFu, 0xFFFFu, 0xFFFFu };
    int edge[4][CHUNK_SIZE], cx, cz, i, k, seen = 0, bad = 0;
    bool keep[CHUNK_SIZE][CHUNK_SIZE];

    stone(&s_c);
    for (cz = -10; cz < 10; cz++)
        for (cx = -10; cx < 10; cx++) {
            terrain_edge_heights(SEED, cx, cz, k_all, edge);
            dungeon_keep_out(&s_c, SEED, cx, cz, s_col, keep);
            for (k = 0; k < 4; k++)
                for (i = 0; i < CHUNK_SIZE; i++)
                    if (edge[k][i] <= TERRAIN_SEA) {
                        int x = k == 0 ? 0 : k == 1 ? CHUNK_SIZE - 1 : i, z = k == 2 ? 0 : k == 3 ? CHUNK_SIZE - 1 : i;

                        seen++;
                        bad += !keep[z][x];
                    }
        }
    CHECK_EQ_INT(seen > 0, 1);
    CHECK_EQ_INT(bad, 0);
}

void test_dungeon_mine(void); /* test_dungeon_mine.c */

void test_dungeon(void)
{
    dungeon_t_plan();
    dungeon_t_room();
    dungeon_t_edge();
    test_dungeon_mine();
}
