/* v0.4.0 world generation underground (gen_more.c): patches of the three
 * cave rocks, moss where a cave touches stone, glow crystals in cave roofs;
 * and that a real new chunk gets them all (worldgen.c). */
#include <stdlib.h>
#include <string.h>

#include "biome.h"
#include "block.h"
#include "chunk.h"
#include "gen_more.h"
#include "structure.h"
#include "terrain.h"
#include "test.h"
#include "test_v040.h"
#include "worldgen.h"

#define TOP 62 /* stone up to this y; the columns' height is TOP + 1 */

/* Stone, with a cave room (air) in the middle and a shallow one just under the top. */
static void cave_chunk(Chunk *c, TerrainColumn col[CHUNK_SIZE][CHUNK_SIZE])
{
    int x, y, z;

    memset(c->blocks, 0, sizeof c->blocks);
    for (y = 0; y <= TOP; y++)
        memset(c->blocks[y], BLOCK_STONE, sizeof c->blocks[y]);
    for (y = 20; y <= 24; y++)
        for (z = 2; z <= 12; z++)
            for (x = 2; x <= 12; x++)
                c->blocks[y][z][x] = BLOCK_AIR;
    for (y = 57; y <= 60; y++)
        for (z = 4; z <= 9; z++)
            for (x = 4; x <= 9; x++)
                c->blocks[y][z][x] = BLOCK_AIR;
    for (z = 0; z < CHUNK_SIZE; z++)
        for (x = 0; x < CHUNK_SIZE; x++)
            col[z][x].height = TOP + 1;
}

static bool open_at(const Chunk *c, int x, int y, int z)
{
    return x >= 0 && x < CHUNK_SIZE && z >= 0 && z < CHUNK_SIZE && y >= 0 && c->blocks[y][z][x] == BLOCK_AIR;
}

static bool is_rock(int b)
{
    return b >= BLOCK_RED_ROCK && b <= BLOCK_DARK_ROCK;
}

/* Made over 40 chunks (seed 2026 and its neighbours). */
static void check_apply(void)
{
    static Chunk c, was;
    static TerrainColumn col[CHUNK_SIZE][CHUNK_SIZE];
    int k, x, y, z, rocks[3] = { 0, 0, 0 }, moss = 0, crystal = 0, bad = 0, stone = 0, exposed = 0, mossy_exposed = 0;

    for (k = 0; k < 40; k++) {
        cave_chunk(&c, col);
        memcpy(&was, &c, sizeof c);
        gen_more_apply(&c, 7u, 300 + k, -400 + k / 2, col);
        for (y = 0; y < WORLD_HEIGHT; y++)
            for (z = 0; z < CHUNK_SIZE; z++)
                for (x = 0; x < CHUNK_SIZE; x++) {
                    int b = c.blocks[y][z][x], was_b = was.blocks[y][z][x];
                    bool near_air = open_at(&c, x + 1, y, z) || open_at(&c, x - 1, y, z) || open_at(&c, x, y + 1, z) ||
                                    open_at(&c, x, y - 1, z) || open_at(&c, x, y, z + 1) || open_at(&c, x, y, z - 1);

                    bad += b != was_b && was_b != BLOCK_STONE; /* only stone is ever replaced */
                    if (was_b == BLOCK_STONE && y >= 2 && y <= TOP - GEN_DEEP && near_air) {
                        exposed++;
                        mossy_exposed += b == BLOCK_MOSS_BLOCK;
                    }
                    stone += was_b == BLOCK_STONE;
                    if (is_rock(b))
                        rocks[b - BLOCK_RED_ROCK]++;
                    if (b == BLOCK_MOSS_BLOCK) {
                        moss++;
                        bad += !near_air || y > TOP + 1 - GEN_DEEP; /* touching a cave, deep enough */
                    }
                    if (b == BLOCK_GLOW_CRYSTAL) {
                        crystal++;
                        bad += !open_at(&c, x, y - 1, z) || y > GEN_CRYSTAL_MAX_Y || y < 2; /* in a cave's roof */
                    }
                }
    }
    CHECK_EQ_INT(bad, 0);
    CHECK_EQ_INT(rocks[0] > 500 && rocks[1] > 500 && rocks[2] > 500, 1); /* each kind: about 3% of 40 chunks' stone / 3 */
    CHECK_EQ_INT((rocks[0] + rocks[1] + rocks[2]) * 100 / stone >= 1 && (rocks[0] + rocks[1] + rocks[2]) * 100 / stone <= 8, 1);
    CHECK_EQ_INT(crystal > 5, 1);
    CHECK_EQ_INT(moss > 200, 1);
    CHECK_EQ_INT(mossy_exposed * 100 / exposed >= 4 && mossy_exposed * 100 / exposed <= 30, 1); /* clumps, not a skin */
}

/* The same chunk, made twice, is the same; nothing but stone changes (ore, water stay). */
static void check_stone_only(void)
{
    static Chunk c, d;
    static TerrainColumn col[CHUNK_SIZE][CHUNK_SIZE];
    int k, y, z, x, changed = 0;

    for (k = 0; k < 6; k++) {
        cave_chunk(&c, col);
        for (y = 8; y <= 50; y++) /* a band of ore, a band of water, a band of dirt */
            memset(c.blocks[y], y < 20 ? BLOCK_COAL_ORE : y < 30 ? BLOCK_WATER : BLOCK_DIRT, sizeof c.blocks[y]);
        for (y = 20; y <= 24; y++)
            for (z = 2; z <= 12; z++)
                for (x = 2; x <= 12; x++)
                    c.blocks[y][z][x] = BLOCK_AIR;
        memcpy(&d, &c, sizeof c);
        gen_more_apply(&c, 99u, 50 + k, 50, col);
        for (y = 8; y <= 50; y++)
            changed += memcmp(c.blocks[y], d.blocks[y], sizeof c.blocks[y]) != 0;
    }
    CHECK_EQ_INT(changed, 0);
    cave_chunk(&c, col);
    cave_chunk(&d, col);
    gen_more_apply(&c, 5u, 12, 13, col);
    gen_more_apply(&d, 5u, 12, 13, col);
    CHECK_EQ_INT(memcmp(&c, &d, sizeof c), 0);
}

/* No rock near the spawn column (as with caves): across seeds, the chunk
 * that holds the spawn has none in the 8 blocks round it, and has rocks beyond. */
static void check_spawn(void)
{
    static Chunk c;
    static TerrainColumn col[CHUNK_SIZE][CHUNK_SIZE];
    int s, x, y, z, near = 0, away = 0;

    for (s = 1; s <= 30; s++) {
        int sx, sz, cx, cz;

        if (!structure_spawn((uint32_t)s, &sx, &sz))
            continue;
        cx = structure_floor_div(sx, CHUNK_SIZE);
        cz = structure_floor_div(sz, CHUNK_SIZE);
        cave_chunk(&c, col);
        gen_more_apply(&c, (uint32_t)s, cx, cz, col);
        for (y = 0; y < WORLD_HEIGHT; y++)
            for (z = 0; z < CHUNK_SIZE; z++)
                for (x = 0; x < CHUNK_SIZE; x++)
                    if (is_rock(c.blocks[y][z][x])) {
                        if (abs(cx * CHUNK_SIZE + x - sx) <= 8 && abs(cz * CHUNK_SIZE + z - sz) <= 8)
                            near++;
                        else
                            away++;
                    }
    }
    CHECK_EQ_INT(near, 0);
    CHECK_EQ_INT(away > 100, 1);
}

/* A real new chunk (world_gen_chunk()): over a few seeds' swamps, jungles
 * and the like, the ground holds the new blocks. */
static void check_world(void)
{
    static Chunk c;
    static const uint32_t k_seeds[] = { 2026u, 1u, 77u, 12345u, 999u, 31337u, 42u, 8u };
    static int seen[BLOCK_COUNT];
    int s, cx, cz, n = 0, x, y, z, b, got = 0;
    static const int k_want[] = { BLOCK_RED_ROCK, BLOCK_PALE_ROCK, BLOCK_DARK_ROCK, BLOCK_MOSS_BLOCK, BLOCK_GLOW_CRYSTAL,
                                  BLOCK_PODZOL, BLOCK_MUD, BLOCK_LILY_PAD, BLOCK_VINE, BLOCK_TULIP, BLOCK_ALLIUM,
                                  BLOCK_CORNFLOWER, BLOCK_SUNFLOWER, BLOCK_TALL_GRASS, BLOCK_LARGE_FERN };

    for (s = 0; s < (int)(sizeof k_seeds / sizeof k_seeds[0]); s++)
        for (cz = -64; cz <= 64; cz += 4)
            for (cx = -64; cx <= 64; cx += 4) {
                int bio = terrain_biome(k_seeds[s], cx * CHUNK_SIZE + 8, cz * CHUNK_SIZE + 8);

                if (bio != BIOME_SWAMP && bio != BIOME_JUNGLE && bio != BIOME_TAIGA && bio != BIOME_PLAINS &&
                    bio != BIOME_FOREST && bio != BIOME_SAVANNA)
                    continue;
                if (n++ > 600)
                    break;
                world_gen_chunk(&c, k_seeds[s], cx, cz);
                for (y = 0; y < WORLD_HEIGHT; y++)
                    for (z = 0; z < CHUNK_SIZE; z++)
                        for (x = 0; x < CHUNK_SIZE; x++)
                            seen[c.blocks[y][z][x]]++;
            }
    for (b = 0; b < (int)(sizeof k_want / sizeof k_want[0]); b++) {
        got += seen[k_want[b]] > 0;
        if (seen[k_want[b]] == 0)
            printf("     (no block %d in %d chunks)\n", k_want[b], n);
    }
    CHECK_EQ_INT(got, (int)(sizeof k_want / sizeof k_want[0]));
}

void test_gen_more2(void)
{
    check_apply();
    check_stone_only();
    check_spawn();
    check_world();
}
