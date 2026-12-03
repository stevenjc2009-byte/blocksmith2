#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "block.h"
#include "caves.h"
#include "chunk.h"
#include "ores.h"
#include "structure.h"
#include "terrain.h"
#include "test.h"
#include "trees.h"
#include "worldgen.h"

/* cav- group: caves (caves.h) and ore (ores.h) in new chunks, over areas of
 * AREA by AREA chunks: each chunk as world_gen_chunk() makes it, against
 * the same chunk made without its ore and caves, so every cell the caves
 * dug is known. The rules hold cell by cell; the caves and ore are there,
 * in sane amounts; and a chunk is the same whatever order chunks are made
 * in. */

#define AREA 6
#define DUG 1       /* a cave dug the cell */
#define WAS_STONE 2 /* stone before the ore and caves */

typedef struct {
    long below;   /* cells under the ground's top */
    long dug;     /* of them, dug by a cave */
    long lava;    /* dug cells that are lava */
    long mouths;  /* dug columns open at their top, on dry land */
    long caverns; /* dug cells whose 3 by 3 by 3 round them is all dug */
    long seams;   /* dug cells with the next chunk's cell beside them dug too */
    long wet;     /* columns under water */
    long ore[4];  /* coal, iron, gold, diamond */
    int ore_lo[4], ore_hi[4];
} Tally;

static Chunk s_got[AREA][AREA];
static uint8_t s_mark[AREA][AREA][WORLD_HEIGHT][CHUNK_SIZE][CHUNK_SIZE]; /* DUG, WAS_STONE */
static TerrainColumn s_col[AREA][AREA][CHUNK_SIZE][CHUNK_SIZE];
static Chunk s_before;
static int s_x0, s_z0; /* the area's first chunk */

/* Cell (wx, y, wz) of the area: its block (-1 outside), and whether a cave dug it. */
static int got(int wx, int y, int wz)
{
    int cx = (wx >> 4) - s_x0, cz = (wz >> 4) - s_z0;

    if (cx < 0 || cx >= AREA || cz < 0 || cz >= AREA || y < 0 || y >= WORLD_HEIGHT)
        return -1;
    return s_got[cz][cx].blocks[y][wz & (CHUNK_SIZE - 1)][wx & (CHUNK_SIZE - 1)];
}

static int mark(int wx, int y, int wz)
{
    int cx = (wx >> 4) - s_x0, cz = (wz >> 4) - s_z0;

    if (cx < 0 || cx >= AREA || cz < 0 || cz >= AREA || y < 0 || y >= WORLD_HEIGHT)
        return 0;
    return s_mark[cz][cx][y][wz & (CHUNK_SIZE - 1)][wx & (CHUNK_SIZE - 1)];
}

static int dug(int wx, int y, int wz)
{
    return mark(wx, y, wz) & DUG;
}

/* Make the area from chunk (x0, z0): each chunk whole, and without its ore and caves. */
static void make_area(uint32_t seed, int x0, int z0)
{
    int i, j, x, y, z;

    s_x0 = x0;
    s_z0 = z0;
    for (j = 0; j < AREA; j++)
        for (i = 0; i < AREA; i++) {
            world_gen_chunk(&s_got[j][i], seed, x0 + i, z0 + j);
            terrain_fill_chunk_columns(&s_before, seed, x0 + i, z0 + j, s_col[j][i]);
            trees_apply(&s_before, seed, x0 + i, z0 + j, s_col[j][i]);
            structure_apply(&s_before, seed, x0 + i, z0 + j);
            for (y = 0; y < WORLD_HEIGHT; y++)
                for (z = 0; z < CHUNK_SIZE; z++)
                    for (x = 0; x < CHUNK_SIZE; x++) {
                        int was = s_before.blocks[y][z][x], now = s_got[j][i].blocks[y][z][x];

                        s_mark[j][i][y][z][x] = (was != now && (now == BLOCK_AIR || now == BLOCK_LAVA) ? DUG : 0) |
                                                (was == BLOCK_STONE ? WAS_STONE : 0);
                    }
        }
}

/* Is any water in column (wx, wz) of the area? */
static int wet_column(int wx, int wz)
{
    int y;

    for (y = 0; y < WORLD_HEIGHT; y++)
        if (block_is_water(got(wx, y, wz)))
            return 1;
    return 0;
}

/* Every cell of the area against the rules, counting what is there. */
static void check_area(uint32_t seed, Tally *t)
{
    int wx, wz, y, k, sx = 0, sz = 0, bad_floor = 0, bad_lava = 0, bad_water = 0, bad_spawn = 0, bad_ore = 0;
    int spawn = structure_spawn(seed, &sx, &sz);
    int lo_x = s_x0 * CHUNK_SIZE, lo_z = s_z0 * CHUNK_SIZE, hi_x = lo_x + AREA * CHUNK_SIZE, hi_z = lo_z + AREA * CHUNK_SIZE;

    for (wz = lo_z; wz < hi_z; wz++)
        for (wx = lo_x; wx < hi_x; wx++) {
            const TerrainColumn *col = &s_col[(wz >> 4) - s_z0][(wx >> 4) - s_x0][wz & 15][wx & 15];
            int h = col->height, near_spawn = spawn && wx - sx <= CAVE_SPAWN_CLEAR && sx - wx <= CAVE_SPAWN_CLEAR &&
                                                wz - sz <= CAVE_SPAWN_CLEAR && sz - wz <= CAVE_SPAWN_CLEAR;
            int water_by = wet_column(wx, wz) || wet_column(wx - 1, wz) || wet_column(wx + 1, wz) ||
                           wet_column(wx, wz - 1) || wet_column(wx, wz + 1);

            t->wet += wet_column(wx, wz);
            bad_floor += got(wx, 0, wz) == BLOCK_AIR || got(wx, 0, wz) == BLOCK_LAVA || dug(wx, 0, wz);
            t->mouths += dug(wx, h, wz) && h > TERRAIN_SEA;
            for (y = 0; y < WORLD_HEIGHT; y++) {
                int b = got(wx, y, wz);

                if (block_is_ore(b)) {
                    k = b - BLOCK_COAL_ORE;
                    if (k >= 0 && k < 4) { /* not lapis, red or emerald ore: their ids are not beside these */
                        t->ore[k]++;
                        t->ore_lo[k] = y < t->ore_lo[k] ? y : t->ore_lo[k];
                        t->ore_hi[k] = y > t->ore_hi[k] ? y : t->ore_hi[k];
                    }
                    bad_ore += !(mark(wx, y, wz) & WAS_STONE) || near_spawn; /* only in stone */
                }
                if (y < h)
                    t->below++;
                if (b == BLOCK_LAVA)
                    bad_lava += y > CAVE_LAVA_Y || !dug(wx, y, wz);
                if (!dug(wx, y, wz))
                    continue;
                t->dug++;
                t->lava += b == BLOCK_LAVA;
                bad_lava += (b == BLOCK_LAVA) != (y <= CAVE_LAVA_Y);
                bad_water += water_by;
                bad_spawn += near_spawn;
                t->seams += ((wx & 15) == 15 && dug(wx + 1, y, wz)) + ((wz & 15) == 15 && dug(wx, y, wz + 1));
                if (y > 0 && y + 1 < WORLD_HEIGHT) {
                    int dx, dy, dz, all = 1;

                    for (dy = -1; dy <= 1; dy++)
                        for (dz = -1; dz <= 1; dz++)
                            for (dx = -1; dx <= 1; dx++)
                                all &= dug(wx + dx, y + dy, wz + dz);
                    t->caverns += all;
                }
            }
        }
    CHECK_EQ_INT(bad_floor, 0); /* the world's floor is whole */
    CHECK_EQ_INT(bad_lava, 0);  /* lava only in caves, and all of a cave under CAVE_LAVA_Y */
    CHECK_EQ_INT(bad_water, 0); /* nothing dug under water or beside it */
    CHECK_EQ_INT(bad_spawn, 0); /* nor at the spawn */
    CHECK_EQ_INT(bad_ore, 0);
}

/* The area made again, its chunks in the other order and each after the
 * one past it: the same chunks. */
static void check_order(uint32_t seed)
{
    static Chunk c;
    int i, j, differ = 0;

    for (j = AREA - 1; j >= 0; j--)
        for (i = AREA - 1; i >= 0; i--) {
            world_gen_chunk(&c, seed, s_x0 + i + 1, s_z0 + j + 1);
            world_gen_chunk(&c, seed, s_x0 + i, s_z0 + j);
            differ += memcmp(&c, &s_got[j][i], sizeof c) != 0;
        }
    CHECK_EQ_INT(differ, 0);
}

/* terrain_edge_heights(): each wanted column just past a side as
 * terrain_height() has it, and the unwanted ones left as they were. */
static void check_edges(uint32_t seed)
{
    int cx, cz, side, t, bad = 0, left = 0, out[4][CHUNK_SIZE];
    unsigned want[4];

    for (cz = -3; cz < 3; cz++)
        for (cx = -3; cx < 3; cx++) {
            for (side = 0; side < 4; side++) { /* every column, or a scatter of them */
                want[side] = (cx + cz + side) % 3 == 0 ? 0xFFFFu : 0x5A3Cu ^ (0x1111u * (unsigned)side);
                for (t = 0; t < CHUNK_SIZE; t++)
                    out[side][t] = -1;
            }
            terrain_edge_heights(seed, cx, cz, want, out);
            for (side = 0; side < 4; side++)
                for (t = 0; t < CHUNK_SIZE; t++) {
                    int x = side == 0 ? -1 : side == 1 ? CHUNK_SIZE : t;
                    int z = side == 2 ? -1 : side == 3 ? CHUNK_SIZE : t;

                    if (want[side] >> t & 1u)
                        bad += out[side][t] != terrain_height(seed, cx * CHUNK_SIZE + x, cz * CHUNK_SIZE + z);
                    else
                        left += out[side][t] == -1 ? 0 : 1;
                }
        }
    CHECK_EQ_INT(bad, 0);
    CHECK_EQ_INT(left, 0);
}

/* Caves keep off the water over chunk edges too: over n by n chunks of
 * terrain alone, nothing is dug in a column on a chunk's side when the
 * next chunk's column just past it is at or under the sea. Some of those
 * columns must be dry on this side, so only the edge rule keeps them. */
static void check_seams(uint32_t seed, int x0, int z0, int n)
{
    static const int k_dx[4] = { -1, 1, 0, 0 }, k_dz[4] = { 0, 0, -1, 1 };
    Chunk *c = &s_got[0][0];
    int cx, cz, x, y, z, s, bad = 0, kept = 0;

    for (cz = z0; cz < z0 + n; cz++)
        for (cx = x0; cx < x0 + n; cx++) {
            terrain_fill_chunk_columns(&s_before, seed, cx, cz, s_col[0][0]);
            memcpy(c, &s_before, sizeof *c);
            caves_apply(c, seed, cx, cz, s_col[0][0]);
            for (z = 0; z < CHUNK_SIZE; z++)
                for (x = 0; x < CHUNK_SIZE; x++)
                    for (s = 0; s < 4; s++) {
                        int nx = x + k_dx[s], nz = z + k_dz[s], d = 0;

                        if ((nx >= 0 && nx < CHUNK_SIZE && nz >= 0 && nz < CHUNK_SIZE) ||
                            terrain_height(seed, cx * CHUNK_SIZE + nx, cz * CHUNK_SIZE + nz) > TERRAIN_SEA)
                            continue; /* in the chunk (check_area's), or dry past the edge */
                        kept += s_col[0][0][z][x].height > TERRAIN_SEA;
                        for (y = 0; y < WORLD_HEIGHT; y++)
                            d |= c->blocks[y][z][x] != s_before.blocks[y][z][x];
                        bad += d;
                    }
        }
    CHECK_EQ_INT(bad, 0);
    CHECK_EQ_INT(kept > 0, 1);
}

static void tally_init(Tally *t)
{
    int k;

    memset(t, 0, sizeof *t);
    for (k = 0; k < 4; k++) {
        t->ore_lo[k] = WORLD_HEIGHT;
        t->ore_hi[k] = -1;
    }
}

void test_caves(void)
{
    static const struct { uint32_t seed; int x0, z0; } k_areas[3] = {
        { 2026u, -6, -6 }, /* the spawn, by the sea */
        { 7u, 6, 0 },      /* a coast */
        { 7u, 6, -12 },    /* dry land */
    };
    static const int k_max[4] = { ORE_COAL_MAX, ORE_IRON_MAX, ORE_GOLD_MAX, ORE_DIAMOND_MAX };
    Tally t;
    int a, k, spawn_x = 0, spawn_z = 0;

    check_edges(2026u);
    check_edges(7u);
    check_seams(7u, -2, -10, 16);     /* a coast */
    check_seams(2026u, -12, -12, 16); /* the spawn, by the sea */
    tally_init(&t);
    for (a = 0; a < 3; a++) {
        make_area(k_areas[a].seed, k_areas[a].x0, k_areas[a].z0);
        check_area(k_areas[a].seed, &t);
        check_order(k_areas[a].seed);
    }
    printf("caves: %ld of %ld cells under the ground dug (%ld lava), %ld mouths, %ld cavern cells, %ld across a seam\n",
           t.dug, t.below, t.lava, t.mouths, t.caverns, t.seams);
    CHECK_EQ_INT(structure_spawn(2026u, &spawn_x, &spawn_z), 1); /* the spawn is in the first area */
    CHECK_EQ_INT(spawn_x >> 4 >= -6 && spawn_x >> 4 < 0 && spawn_z >> 4 >= -6 && spawn_z >> 4 < 0, 1);
    CHECK_EQ_INT(t.wet > 1000, 1);                 /* water to keep clear of */
    CHECK_EQ_INT(t.dug * 100 > t.below, 1);        /* caves: over 1 in 100 cells */
    CHECK_EQ_INT(t.dug * 10 < t.below, 1);         /* but under 1 in 10 */
    CHECK_EQ_INT(t.lava > 0 && t.lava < t.dug / 2, 1);
    CHECK_EQ_INT(t.mouths > 0, 1);
    CHECK_EQ_INT(t.caverns > 0, 1);
    CHECK_EQ_INT(t.seams > 0, 1);                  /* caves run on over chunk edges */
    for (k = 0; k < 4; k++) {
        CHECK_EQ_INT(t.ore[k] > 0, 1);
        CHECK_EQ_INT(t.ore_lo[k] > ORE_MIN, 1);
        CHECK_EQ_INT(t.ore_hi[k] <= k_max[k], 1); /* no diamond over ORE_DIAMOND_MAX, and so on */
    }
    CHECK_EQ_INT(t.ore[0] > t.ore[2] && t.ore[1] > t.ore[2] && t.ore[2] > t.ore[3], 1); /* gold rarer, diamond rarest */
}
