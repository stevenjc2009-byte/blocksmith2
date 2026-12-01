#include <stdio.h>
#include <stdlib.h>

#include "biome.h"
#include "block.h"
#include "ores.h"
#include "structure.h"
#include "terrain.h"
#include "test.h"
#include "trees.h"
#include "worldgen.h"

/* dye- group: the new blocks in new worlds (seed 2026). Lapis ore only at
 * ORE_MIN + 1 .. ORE_LAPIS_MAX; cocoa pods only on the side of a jungle
 * log, facing out of it, in jungle; lily of the valley only in forest and
 * birch forest, on grass. Prints the one of each nearest the spawn. */

#define SEED 2026u
#define AREA 4 /* chunks each way round a spot */

typedef struct {
    int n, x, y, z;
    long best; /* squared distance from the spawn of (x, y, z) */
} Found;

static Chunk s_c;
static int s_sx, s_sz;

static void note(Found *f, int x, int y, int z)
{
    long d = (long)(x - s_sx) * (x - s_sx) + (long)(z - s_sz) * (z - s_sz);

    if (f->n++ == 0 || d < f->best)
        f->best = d, f->x = x, f->y = y, f->z = z;
}

/* Every chunk within AREA of chunk (cx0, cz0): each new block found is
 * checked and noted; bad counts the ones out of place. */
static void scan(int cx0, int cz0, Found *lapis, Found *pod, Found *lily, int *bad)
{
    int cx, cz, x, y, z;

    for (cz = cz0 - AREA; cz <= cz0 + AREA; cz++)
        for (cx = cx0 - AREA; cx <= cx0 + AREA; cx++) {
            world_gen_chunk(&s_c, SEED, cx, cz);
            for (y = 1; y < WORLD_HEIGHT - 1; y++)
                for (z = 0; z < CHUNK_SIZE; z++)
                    for (x = 0; x < CHUNK_SIZE; x++) {
                        int b = s_c.blocks[y][z][x], wx = cx * CHUNK_SIZE + x, wz = cz * CHUNK_SIZE + z;

                        if (b == BLOCK_LAPIS_ORE) {
                            *bad += y <= ORE_MIN || y > ORE_LAPIS_MAX;
                            note(lapis, wx, y, wz);
                        } else if (block_is_cocoa(b)) {
                            int f = block_cocoa_face(b), lx = x - block_face_dx(f), lz = z - block_face_dz(f);

                            /* its log is in the same chunk (trees_cocoa()) */
                            *bad += lx < 0 || lx >= CHUNK_SIZE || lz < 0 || lz >= CHUNK_SIZE ||
                                    s_c.blocks[y][lz][lx] != BLOCK_JUNGLE_LOG || s_c.biome[lz][lx] != BIOME_JUNGLE;
                            note(pod, wx, y, wz);
                        } else if (b == BLOCK_LILY_OF_THE_VALLEY) {
                            *bad += s_c.blocks[y - 1][z][x] != BLOCK_GRASS ||
                                    (s_c.biome[z][x] != BIOME_FOREST && s_c.biome[z][x] != BIOME_BIRCH_FOREST);
                            note(lily, wx, y, wz);
                        }
                    }
        }
}

/* The nearest column of biome b to the spawn, looking out square by
 * square every 16 blocks; false if none within reach. */
static bool nearest(int b, int *x, int *z)
{
    int r, i;

    for (r = 0; r <= 4096; r += 16)
        for (i = -r; i <= r; i += 16) {
            const int k[4][2] = { { i, -r }, { i, r }, { -r, i }, { r, i } };
            int j;

            for (j = 0; j < 4; j++)
                if ((int)terrain_biome(SEED, s_sx + k[j][0], s_sz + k[j][1]) == b) {
                    *x = s_sx + k[j][0], *z = s_sz + k[j][1];
                    return true;
                }
        }
    return false;
}

static void print(const char *what, const Found *f)
{
    printf("     (dye-: %s nearest the spawn (%d, %d): %d, %d, %d; %d seen)\n", what, s_sx, s_sz, f->x, f->y, f->z,
           f->n);
}

void test_dye_gen(void)
{
    Found lapis = { 0 }, pod = { 0 }, lily = { 0 };
    int bad = 0, jx, jz, fx, fz, b;
    unsigned r;

    /* No lily from any biome but the two forests, on anything but grass. */
    for (b = 0; b < BIOME_COUNT; b++)
        for (r = 0; r < 256; r++) {
            bad += plant_for(b, BLOCK_GRASS, r) == BLOCK_LILY_OF_THE_VALLEY && b != BIOME_FOREST &&
                   b != BIOME_BIRCH_FOREST;
            bad += plant_for(b, BLOCK_DIRT, r) == BLOCK_LILY_OF_THE_VALLEY;
        }
    CHECK_EQ_INT(bad, 0);
    CHECK_EQ_INT(structure_spawn(SEED, &s_sx, &s_sz), 1);
    scan(structure_floor_div(s_sx, CHUNK_SIZE), structure_floor_div(s_sz, CHUNK_SIZE), &lapis, &pod, &lily, &bad);
    CHECK_EQ_INT(lapis.n > 0, 1);
    CHECK_EQ_INT(nearest(BIOME_JUNGLE, &jx, &jz), 1);
    scan(structure_floor_div(jx, CHUNK_SIZE), structure_floor_div(jz, CHUNK_SIZE), &lapis, &pod, &lily, &bad);
    CHECK_EQ_INT(pod.n > 0, 1);
    CHECK_EQ_INT(nearest(BIOME_FOREST, &fx, &fz) || nearest(BIOME_BIRCH_FOREST, &fx, &fz), 1);
    scan(structure_floor_div(fx, CHUNK_SIZE), structure_floor_div(fz, CHUNK_SIZE), &lapis, &pod, &lily, &bad);
    CHECK_EQ_INT(lily.n > 0, 1);
    CHECK_EQ_INT(bad, 0);
    print("lapis ore", &lapis);
    print("cocoa pod", &pod);
    print("lily of the valley", &lily);
}
