#include <stdint.h>
#include <stdio.h>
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

/* fxp- (12-01): water_mesh_build_after(), the water mesh on the light the
 * blocks' mesh just worked out, writes the very vertices
 * water_mesh_build() does: over generated worlds with torches set by the
 * water, a chunk of water alone (no blocks' mesh, so no light to take),
 * and light_reuse()'s own rules. */

#define VERTS 100000

static World s_w;
static MeshVertex s_a[VERTS], s_b[VERTS];

/* Chunk (cx, cz)'s water both ways, as meshes.c's build_mesh() and as
 * before; 1 when they differ. *took counts the times the water's rows
 * were in the blocks' light. */
static int pair(int cx, int cz, int *took, int *over)
{
    const Chunk *c = world_chunk(&s_w, cx, cz), *nb[NB_COUNT];
    int f, g, na, nb_v, y, wlo = -1, whi = -1;
    bool lit;

    if (c == NULL)
        return 0;
    world_neighbours(&s_w, cx, cz, nb);
    f = water_mesh_count(c, nb);
    if (f == 0)
        return 0;
    if (f * MESH_FACE_VERTS > VERTS) {
        (*over)++;
        return 0;
    }
    light_forget();
    light_sky_forget();
    g = chunk_mesh_count(c, nb);
    if (g * MESH_FACE_VERTS > VERTS) {
        (*over)++;
        return 0;
    }
    if (g)
        chunk_mesh_build(c, nb, 0.0f, 0.0f, s_b, g * MESH_FACE_VERTS);
    for (y = 0; y < WORLD_HEIGHT; y++) {
        int i;

        for (i = 0; i < CHUNK_SIZE * CHUNK_SIZE; i++)
            if (block_is_water(c->blocks[y][i / CHUNK_SIZE][i % CHUNK_SIZE])) {
                wlo = wlo < 0 ? y : wlo;
                whi = y;
                break;
            }
    }
    *took += light_reuse(c, nb, wlo, whi, &lit);
    nb_v = water_mesh_build_after(c, nb, 3.0f, -5.0f, s_b, f * MESH_FACE_VERTS);
    na = water_mesh_build(c, nb, 3.0f, -5.0f, s_a, f * MESH_FACE_VERTS);
    return na != nb_v || na <= 0 || memcmp(s_a, s_b, sizeof s_a[0] * (size_t)na) != 0;
}

/* Torches on the water's edge: on the first open cell over a water cell
 * by every 9th column, so many water meshes are lit. */
static int torches(int cx0, int cz0, int n)
{
    int x, y, z, put = 0;

    for (z = cz0 * CHUNK_SIZE; z < (cz0 + n) * CHUNK_SIZE; z += 3)
        for (x = cx0 * CHUNK_SIZE + (z / 3) % 3; x < (cx0 + n) * CHUNK_SIZE; x += 9)
            for (y = WORLD_HEIGHT - 2; y > 0; y--)
                if (block_is_water(world_get(&s_w, x, y, z))) {
                    if (world_get(&s_w, x, y + 1, z) == BLOCK_AIR) {
                        world_set(&s_w, x, y + 1, z, BLOCK_TORCH);
                        put++;
                    }
                    break;
                }
    return put;
}

static void generated(void)
{
    static const uint32_t k_seeds[3] = { 2026u, 77u, 12345u };
    int s, cx, cz, bad = 0, took = 0, waters = 0, over = 0, put = 0;

    for (s = 0; s < 3; s++) {
        world_init(&s_w, k_seeds[s]);
        for (cz = -5; cz <= 5; cz++)
            for (cx = -5; cx <= 5; cx++)
                world_load(&s_w, cx, cz);
        for (cz = -4; cz <= 4; cz++)
            for (cx = -4; cx <= 4; cx++)
                bad += pair(cx, cz, &took, &over);
        put += torches(-4, -4, 9);
        for (cz = -4; cz <= 4; cz++)
            for (cx = -4; cx <= 4; cx++) {
                int before = took;

                bad += pair(cx, cz, &took, &over);
                waters += took != before;
            }
    }
    CHECK_EQ_INT(bad, 0);
    CHECK_EQ_INT(over, 0);
    CHECK_EQ_INT(took > 60 && waters > 30 && put > 100, 1);
    printf("     (water light: %d water meshes took the blocks' light, %d lit ones, %d torches by water)\n",
           took, waters, put);
}

/* A chunk of water alone has no blocks' mesh, which works out no light: its
 * water must not take the light of an older build of it, here from before
 * a torch was put beside it. */
static void alone(void)
{
    int cx, cz, took = 0, over = 0, bad = 0;

    world_init(&s_w, 1u);
    for (cz = -1; cz <= 1; cz++)
        for (cx = -1; cx <= 1; cx++) {
            world_load(&s_w, cx, cz);
            chunk_clear(test_slot_chunk(&s_w, cx, cz));
        }
    world_set(&s_w, 15, 60, 5, BLOCK_WATER);
    world_set(&s_w, 4, 20, 4, BLOCK_STONE);
    bad += pair(0, 0, &took, &over); /* blocks' light, then the water's own */
    world_set(&s_w, 4, 20, 4, BLOCK_AIR);      /* no blocks' mesh now */
    world_set(&s_w, 16, 60, 5, BLOCK_LANTERN); /* in the next chunk, by the water */
    bad += pair(0, 0, &took, &over);
    CHECK_EQ_INT(bad, 0);
    CHECK_EQ_INT(over, 0);
    CHECK_EQ_INT(took, 1); /* the first time only */
}

/* light_reuse()'s rules, for light and sky light alike. */
static void rules(void)
{
    const Chunk *nb[NB_COUNT], *other[NB_COUNT], *c, *d;
    bool lit = false, shaded = false;
    int k;

    world_init(&s_w, 2026u);
    for (k = -2; k <= 2; k++) {
        world_load(&s_w, k, 0);
        world_load(&s_w, k, 1);
        world_load(&s_w, k, -1);
    }
    c = world_chunk(&s_w, 0, 0);
    d = world_chunk(&s_w, 1, 0);
    world_neighbours(&s_w, 0, 0, nb);
    world_neighbours(&s_w, 1, 0, other);
    light_build(c, nb, 10, 20);
    light_sky_build(c, nb, 10, 20);
    CHECK_EQ_INT(light_reuse(c, nb, 12, 18, &lit) && light_sky_reuse(c, nb, 10, 20, &shaded), 1);
    CHECK_EQ_INT(light_reuse(c, nb, 9, 18, &lit) || light_sky_reuse(c, nb, 9, 18, &shaded), 0);
    CHECK_EQ_INT(light_reuse(c, nb, 12, 21, &lit) || light_sky_reuse(c, nb, 12, 21, &shaded), 0);
    CHECK_EQ_INT(light_reuse(d, other, 12, 18, &lit) || light_sky_reuse(d, other, 12, 18, &shaded), 0);
    CHECK_EQ_INT(light_reuse(c, other, 12, 18, &lit) || light_sky_reuse(c, other, 12, 18, &shaded), 0);
    CHECK_EQ_INT(light_reuse(c, NULL, 12, 18, &lit) || light_sky_reuse(c, NULL, 12, 18, &shaded), 0);
    light_build(c, nb, -5, WORLD_HEIGHT + 5); /* asked past the world: clamped */
    light_sky_build(c, nb, -5, WORLD_HEIGHT + 5);
    CHECK_EQ_INT(light_reuse(c, nb, -9, WORLD_HEIGHT + 9, &lit) &&
                     light_sky_reuse(c, nb, 0, WORLD_HEIGHT - 1, &shaded), 1);
    light_forget();
    light_sky_forget();
    CHECK_EQ_INT(light_reuse(c, nb, 12, 18, &lit) || light_sky_reuse(c, nb, 12, 18, &shaded), 0);
    light_build(c, nb, 10, 20);
    light_sky_build(c, nb, 10, 20);
    light_build(NULL, nb, 10, 20); /* works nothing out */
    light_sky_build(NULL, nb, 10, 20);
    CHECK_EQ_INT(light_reuse(c, nb, 12, 18, &lit) || light_sky_reuse(c, nb, 12, 18, &shaded), 0);
    light_build(c, nb, 30, 20); /* no rows */
    light_sky_build(c, nb, 30, 20);
    CHECK_EQ_INT(light_reuse(c, nb, 25, 25, &lit) || light_sky_reuse(c, nb, 25, 25, &shaded), 0);
}

void test_water_reuse(void)
{
    rules();
    alone();
    generated();
}
