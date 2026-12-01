#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "block.h"
#include "chunk.h"
#include "chunk_mesh.h"
#include "light.h"
#include "light_sky.h"
#include "mesh.h"
#include "test.h"
#include "water_mesh.h"
#include "world.h"

/* fxp- (12-01): light_touched_mask(), the torch light's stale chunks less
 * the box's far corners, never leaves out a chunk that changed.
 * - levels(): lights put, taken away, walled in and let out at every
 *   column of a chunk on a floor in open air; each chunk whose torch light
 *   (every sampled cell) changed must be in the mask.
 * - meshes(): lights put and walled in in dark caves of a generated world;
 *   each chunk whose meshes (blocks' and water's) changed must be one
 *   meshes.c rebuilds: world_touched_chunks(), the mask, or the sky box.
 * Both also count the chunks the mask spares, so neither passes by sparing
 * nothing. */

#define SIDE 7 /* chunks -3 to 3 round the change's */
#define FLOOR 40

static World s_w;

static uint32_t fnv(uint32_t h, const void *p, size_t n)
{
    const unsigned char *b = p;

    while (n--)
        h = (h ^ *b++) * 16777619u;
    return h;
}

static bool in_mask(uint32_t mask, int dx, int dz)
{
    return dx >= -2 && dx <= 2 && dz >= -2 && dz <= 2 &&
           (mask >> ((dz + 2) * LIGHT_TOUCH_SIDE + dx + 2) & 1u);
}

/* What every chunk round chunk (cx0, cz0) gives: its torch light over the
 * rows ylo .. yhi (levels), or its two meshes (no levels). */
static void sums(int cx0, int cz0, bool levels, int ylo, int yhi, uint32_t out[SIDE][SIDE])
{
    static MeshVertex s_v[100000];
    int i, j, x, y, z;

    for (j = 0; j < SIDE; j++)
        for (i = 0; i < SIDE; i++) {
            const Chunk *c = world_chunk(&s_w, cx0 + i - 3, cz0 + j - 3), *nb[NB_COUNT];
            uint32_t h = 2166136261u;
            int f, n;

            out[j][i] = 0;
            if (c == NULL)
                continue;
            world_neighbours(&s_w, cx0 + i - 3, cz0 + j - 3, nb);
            if (levels) {
                if (light_build(c, nb, ylo, yhi))
                    for (y = ylo; y <= yhi; y++)
                        for (z = -1; z <= CHUNK_SIZE; z++)
                            for (x = -1; x <= CHUNK_SIZE; x++) {
                                uint8_t l = (uint8_t)light_level(x, y, z);

                                h = fnv(h, &l, 1);
                            }
            } else {
                f = chunk_mesh_count(c, nb);
                n = f && f * MESH_FACE_VERTS <= 100000 ? chunk_mesh_build(c, nb, 0, 0, s_v, f * MESH_FACE_VERTS) : 0;
                h = fnv(h, s_v, sizeof s_v[0] * (size_t)(n > 0 ? n : 0));
                f = water_mesh_count(c, nb);
                n = f && f * MESH_FACE_VERTS <= 100000 ? water_mesh_build(c, nb, 0, 0, s_v, f * MESH_FACE_VERTS) : 0;
                h = fnv(h ^ 1u, s_v, sizeof s_v[0] * (size_t)(n > 0 ? n : 0));
            }
            out[j][i] = h;
        }
}

typedef struct {
    int missed, spared, changed;
} Tally;

/* Set block (x, y, z) to b and check the chunks that changed against the
 * mask (and, for meshes, the rest of meshes.c's rebuilds). */
static void edit(int x, int y, int z, int b, bool levels, Tally *t)
{
    uint32_t before[SIDE][SIDE], after[SIDE][SIDE], mask;
    int cx0 = block_to_chunk(x), cz0 = block_to_chunk(z), old = world_get(&s_w, x, y, z);
    int touched[WORLD_TOUCHED_MAX][2], n, k, i, j, box[4], sky[4];
    bool torch = block_emits_light(old) || block_emits_light(b), lit, shaded;

    sums(cx0, cz0, levels, y - LIGHT_REACH - 2, y + LIGHT_REACH + 2, before);
    world_set(&s_w, x, y, z, b);
    sums(cx0, cz0, levels, y - LIGHT_REACH - 2, y + LIGHT_REACH + 2, after);
    mask = light_touched_mask(&s_w, x, y, z, torch);
    lit = light_touched_box(&s_w, x, y, z, torch, box);
    shaded = light_sky_touched_box(&s_w, x, y, z, sky);
    n = world_touched_chunks(&s_w, x, z, touched);
    for (j = 0; j < SIDE; j++)
        for (i = 0; i < SIDE; i++) {
            int cx = cx0 + i - 3, cz = cz0 + j - 3;
            bool rebuilt = in_mask(mask, i - 3, j - 3);

            if (!levels) {
                for (k = 0; k < n; k++)
                    rebuilt |= touched[k][0] == cx && touched[k][1] == cz;
                rebuilt |= shaded && cx >= sky[0] && cx <= sky[2] && cz >= sky[1] && cz <= sky[3];
            }
            t->changed += before[j][i] != after[j][i];
            t->missed += before[j][i] != after[j][i] && !rebuilt;
            /* in the old box, now left alone */
            t->spared += lit && !rebuilt && world_chunk(&s_w, cx, cz) && cx >= box[0] && cx <= box[2] &&
                         cz >= box[1] && cz <= box[3];
        }
}

static void levels(void)
{
    static const int k_z[5] = { 0, 1, 7, 14, 15 };
    static const int k_lit[3] = { BLOCK_LANTERN, BLOCK_TORCH, BLOCK_LAVA };
    Tally t = { 0, 0, 0 };
    int cx, cz, y, x, k;

    world_init(&s_w, 1u);
    for (cz = -3; cz <= 3; cz++)
        for (cx = -3; cx <= 3; cx++) {
            world_load(&s_w, cx, cz);
            chunk_clear(test_slot_chunk(&s_w, cx, cz));
            for (y = 0; y < FLOOR; y++)
                memset(test_slot_chunk(&s_w, cx, cz)->blocks[y], BLOCK_STONE,
                       sizeof test_slot_chunk(&s_w, cx, cz)->blocks[y]);
        }
    for (k = 0; k < 5; k++)
        for (x = 0; x < CHUNK_SIZE; x++) {
            int z = k_z[k], b = k_lit[(x + k) % 3];

            edit(x, FLOOR, z, b, true, &t);                 /* a light put down */
            edit(x, FLOOR + 1, z, BLOCK_STONE, true, &t);   /* walled over */
            edit(x, FLOOR + 1, z, BLOCK_AIR, true, &t);     /* and opened */
            edit(x, FLOOR, z, BLOCK_AIR, true, &t);         /* taken away */
        }
    CHECK_EQ_INT(t.missed, 0);
    CHECK_EQ_INT(t.changed > 1000 && t.spared > 100, 1);
    printf("     (light mask: %d chunks relit, %d of the old box's spared, %d missed)\n", t.changed,
           t.spared, t.missed);
}

static void meshes(void)
{
    static const int k_lit[3] = { BLOCK_LANTERN, BLOCK_TORCH, BLOCK_LAVA };
    Tally t = { 0, 0, 0 };
    int cx, cz, x, y, z, found = 0;

    world_init(&s_w, 2026u);
    for (cz = 6 - 5; cz <= 6 + 5; cz++)
        for (cx = 6 - 5; cx <= 6 + 5; cx++)
            world_load(&s_w, cx, cz);
    /* Dark cave air on a floor, in the middle 3 x 3 chunks, some near sides. */
    for (z = 5 * 16 + 1; z < 8 * 16 && found < 5; z += 7)
        for (x = 5 * 16 + 1; x < 8 * 16 && found < 5; x += 6)
            for (y = 8; y < 50; y++)
                if (world_get(&s_w, x, y, z) == BLOCK_AIR && block_opaque(world_get(&s_w, x, y - 1, z)) &&
                    world_get(&s_w, x + 1, y, z) == BLOCK_AIR && light_sky_world(&s_w, x, y, z) == 0 &&
                    light_world_level(&s_w, x, y, z) == 0) {
                    edit(x, y, z, k_lit[found % 3], false, &t);
                    edit(x + 1, y, z, BLOCK_STONE, false, &t);
                    edit(x + 1, y, z, BLOCK_AIR, false, &t);
                    edit(x, y, z, BLOCK_AIR, false, &t);
                    found++;
                    break;
                }
    CHECK_EQ_INT(found, 5);
    CHECK_EQ_INT(t.missed, 0);
    CHECK_EQ_INT(t.changed > 20 && t.spared > 10, 1);
    printf("     (light mask in caves: %d meshes changed, %d of the old box's spared, %d missed)\n",
           t.changed, t.spared, t.missed);
}

void test_light_touch(void)
{
    levels();
    meshes();
}
