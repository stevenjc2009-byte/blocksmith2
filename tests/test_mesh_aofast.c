#include <stdlib.h>
#include <string.h>

#include "block.h"
#include "chunk_mesh.h"
#include "chunk_mesh_ao.h"
#include "test.h"

/* opt-mesh (12-02), OPT-19: a face with nothing opaque round its own
 * neighbour takes a fast path for its corner shadows and light. Random
 * chunks (with random neighbours, some missing) built with the fast path
 * and without it must come out byte for byte the same, and the fast path
 * must actually be taken, and not for every face. */

static uint32_t s_rand;

static int next(int n)
{
    s_rand = s_rand * 1103515245u + 12345u;
    return (int)((s_rand >> 8) % (uint32_t)n);
}

/* Mostly air, so faces are seen; opaque, glass, leaves, plants, water,
 * torches (lit) and slabs (shaped) among it. Rows above `roof` stay air
 * but for a few blocks, so some cells are under open sky and some not. */
static void fill(Chunk *c, int roof)
{
    static const int k_kinds[] = { BLOCK_STONE, BLOCK_GRASS, BLOCK_GLASS, BLOCK_OAK_LEAVES,
                                   BLOCK_SHORT_GRASS, BLOCK_WATER, BLOCK_TORCH, BLOCK_STONE_SLAB,
                                   BLOCK_DIRT, BLOCK_LANTERN };
    int x, y, z;

    chunk_clear(c);
    for (y = 0; y < 48; y++)
        for (z = 0; z < CHUNK_SIZE; z++)
            for (x = 0; x < CHUNK_SIZE; x++) {
                int r = next(100);

                if (y > roof && r < 97)
                    continue;
                if (r < 55)
                    continue;
                c->blocks[y][z][x] = (uint8_t)k_kinds[next((int)(sizeof k_kinds / sizeof k_kinds[0]))];
            }
    for (z = 0; z < CHUNK_SIZE; z++)
        for (x = 0; x < CHUNK_SIZE; x++)
            c->biome[z][x] = (uint8_t)next(4);
}

static int build(const Chunk *c, const Chunk *const nb[NB_COUNT], bool fast, MeshVertex *out, int max)
{
    chunk_mesh_ao_fast(fast);
    return chunk_mesh_build(c, nb, 16.0f, -32.0f, out, max);
}

void test_mesh_ao_fast(void)
{
    Chunk *ch = malloc(NB_COUNT * sizeof *ch + sizeof *ch);
    const Chunk *nb[NB_COUNT];
    int round, k, bad = 0, faces = 0;
    long before, fast;
    MeshVertex *a, *b;
    const int max = 60000 * MESH_FACE_VERTS;

    a = malloc((size_t)max * sizeof *a);
    b = malloc((size_t)max * sizeof *b);
    s_rand = 2026u;
    before = chunk_mesh_ao_fast_faces();
    for (round = 0; round < 24; round++) {
        int na, nb_;

        for (k = 0; k <= NB_COUNT; k++)
            fill(&ch[k], 8 + next(40));
        for (k = 0; k < NB_COUNT; k++)
            nb[k] = next(5) == 0 ? NULL : &ch[k + 1];
        na = build(&ch[0], nb, false, a, max);
        nb_ = build(&ch[0], nb, true, b, max);
        bad += na != nb_ || na <= 0 || memcmp(a, b, (size_t)na * sizeof *a) != 0;
        faces += na / MESH_FACE_VERTS;
    }
    fast = chunk_mesh_ao_fast_faces() - before;
    chunk_mesh_ao_fast(true);
    CHECK_EQ_INT(bad, 0);
    /* Taken for some faces, and the full path for others. */
    CHECK_EQ_INT(fast > faces / 20, 1);
    CHECK_EQ_INT(fast < faces, 1);
    free(a);
    free(b);
    free(ch);
}
