#include <stdlib.h>
#include <string.h>

#include "block.h"
#include "chunk_mesh.h"
#include "light.h"
#include "light_sky.h"
#include "mesh_job.h"
#include "mesh_pack.h"
#include "test.h"
#include "water_mesh.h"
#include "world.h"

/* opt-mesh (12-02): golden hashes of the meshes and the light. The mesh
 * speed-ups (one-pass build, corner shadow fast path, a chunk's light kept
 * as a summary, ...) must change no vertex byte and no light level: every
 * hash below was recorded on the code before them. Scenes: seed 2026's
 * ground (forest, sea, caves; the loaded region's edge chunks have missing
 * neighbours), and a flat world with water, leaves, plants and shaped
 * blocks, and lights of every kind beside and across chunk borders; then
 * edits made after everything was built once (a torch placed and taken,
 * a skylight dug through a roof), and the same World reloaded with the
 * other scene, so nothing kept from before may stand.
 * blk- (12-06): the three seed 2026 hashes of the meshes (whole, job and
 * edits) redone on purpose: its new land holds flowers, tall grass, mud,
 * podzol and cave rocks (test_gen_golden.c). The light hashes and the flat
 * scene's kept their values. */

static World s_w;

#define LO (SMALL_MIN * CHUNK_SIZE)
#define HI ((SMALL_MIN + SMALL_CHUNKS) * CHUNK_SIZE)

static uint32_t fnv(uint32_t h, const void *p, size_t n)
{
    const unsigned char *b = p;
    size_t i;

    for (i = 0; i < n; i++)
        h = (h ^ b[i]) * 16777619u;
    return h;
}

static uint32_t fnv_int(uint32_t h, int v)
{
    return fnv(h, &v, sizeof v);
}

typedef struct {
    int live;
} GMem;

static void *g_room(void *ctx, size_t bytes, int cx, int cz)
{
    (void)cx;
    (void)cz;
    ((GMem *)ctx)->live++;
    return malloc(bytes);
}

static void g_release(void *ctx, void *p)
{
    if (p) {
        ((GMem *)ctx)->live--;
        free(p);
    }
}

static void g_flush(void *ctx, const void *p, size_t bytes)
{
    (void)ctx;
    (void)p;
    (void)bytes;
}

/* The hashes of one World: blocks' meshes built whole, the mesh jobs'
 * packed meshes and water, torch and sky levels of every chunk's grid,
 * and the world-cell light of things outside a mesh. */
enum { G_WHOLE, G_JOB, G_TORCH, G_SKY, G_CELLS, G_COUNT };

/* What the scenes held, so a hash cannot pass on an empty one: chunks lit
 * by a light, chunks under a roof or leaves, water vertices, packed
 * meshes. */
static int s_lit, s_shaded, s_water, s_packed;

static void hash_chunk(int cx, int cz, uint32_t h[G_COUNT])
{
    const Chunk *nb[NB_COUNT], *c;
    float ox = (float)(cx * CHUNK_SIZE), oz = (float)(cz * CHUNK_SIZE);
    GMem m = { 0 };
    MeshJobOps ops = { g_room, g_release, g_flush, &m };
    MeshJob j;
    MeshVertex *v;
    PackedVertex *p;
    int faces, n, x, y, z;

    world_neighbours(&s_w, cx, cz, nb);
    c = world_chunk(&s_w, cx, cz);
    if (!c)
        return;
    faces = chunk_mesh_count(c, nb);
    v = malloc((size_t)(faces + 1) * MESH_FACE_VERTS * sizeof *v);
    n = chunk_mesh_build(c, nb, ox, oz, v, faces * MESH_FACE_VERTS);
    h[G_WHOLE] = fnv_int(h[G_WHOLE], n);
    if (n > 0)
        h[G_WHOLE] = fnv(h[G_WHOLE], v, (size_t)n * sizeof *v);
    free(v);

    mesh_job_start(&j, c, nb, cx, cz);
    mesh_job_finish(&j, &ops);
    h[G_JOB] = fnv_int(h[G_JOB], j.result);
    h[G_JOB] = fnv_int(h[G_JOB], j.verts);
    h[G_JOB] = fnv_int(h[G_JOB], j.packed);
    if (j.mesh)
        h[G_JOB] = fnv(h[G_JOB], j.mesh,
                       (size_t)j.verts * (j.packed ? sizeof(PackedVertex) : sizeof(MeshVertex)));
    /* OPT-12: the water as before it was packed, and the job's, its packing. */
    faces = water_mesh_count(c, nb);
    v = malloc((size_t)(faces + 1) * MESH_FACE_VERTS * sizeof *v);
    p = malloc((size_t)(faces + 1) * MESH_QUAD_VERTS * sizeof *p);
    n = water_mesh_build(c, nb, ox, oz, v, faces * MESH_FACE_VERTS);
    h[G_JOB] = fnv_int(h[G_JOB], n);
    if (n > 0)
        h[G_JOB] = fnv(h[G_JOB], v, (size_t)n * sizeof *v);
    CHECK_EQ_INT(mesh_pack(v, n, ox, oz, p), j.water_verts);
    CHECK_EQ_INT(n == 0 || memcmp(p, j.water, (size_t)j.water_verts * sizeof *p) == 0, 1);
    free(v);
    free(p);
    g_release(&m, j.mesh);
    g_release(&m, j.water);
    CHECK_EQ_INT(m.live, 0);

    s_water += j.water_verts;
    s_packed += j.packed;
    x = light_build(c, nb, 0, WORLD_HEIGHT - 1);
    s_lit += x;
    h[G_TORCH] = fnv_int(h[G_TORCH], x);
    x = light_sky_build(c, nb, 0, WORLD_HEIGHT - 1);
    s_shaded += x;
    h[G_SKY] = fnv_int(h[G_SKY], x);
    for (x = -1; x <= CHUNK_SIZE; x++)
        for (z = -1; z <= CHUNK_SIZE; z++)
            for (y = 0; y < WORLD_HEIGHT; y++) {
                h[G_TORCH] = fnv_int(h[G_TORCH], light_level(x, y, z));
                h[G_SKY] = fnv_int(h[G_SKY], light_sky_level(x, y, z));
            }
}

static void hash_world(uint32_t h[G_COUNT])
{
    int cx, cz, x, y, z, k;

    s_lit = s_shaded = s_water = s_packed = 0;
    for (k = 0; k < G_COUNT; k++)
        h[k] = 2166136261u;
    for (cz = SMALL_MIN; cz < SMALL_MIN + SMALL_CHUNKS; cz++)
        for (cx = SMALL_MIN; cx < SMALL_MIN + SMALL_CHUNKS; cx++)
            hash_chunk(cx, cz, h);
    for (x = LO - 1; x <= HI; x += 3)
        for (z = LO - 1; z <= HI; z += 3)
            for (y = 2; y < 100; y += 4) {
                float t = light_world_t(&s_w, x, y, z);

                h[G_CELLS] = fnv_int(h[G_CELLS], light_world_level(&s_w, x, y, z));
                h[G_CELLS] = fnv_int(h[G_CELLS], light_sky_world(&s_w, x, y, z));
                h[G_CELLS] = fnv(h[G_CELLS], &t, sizeof t);
            }
}

/* Which chunks an edit at (x, y, z) says to rebuild for light. */
static uint32_t hash_touched(uint32_t h, int x, int y, int z)
{
    int box[4] = { 0, 0, 0, 0 }, e;

    for (e = 0; e < 2; e++) {
        h = fnv_int(h, light_touched_box(&s_w, x, y, z, e != 0, box));
        h = fnv(h, box, sizeof box);
        h = fnv_int(h, (int)light_touched_mask(&s_w, x, y, z, e != 0));
    }
    h = fnv_int(h, light_sky_touched_box(&s_w, x, y, z, box));
    return fnv(h, box, sizeof box);
}

static int top_solid(int x, int z)
{
    int y = WORLD_HEIGHT - 1;

    while (y > 0 && world_get(&s_w, x, y, z) == BLOCK_AIR)
        y--;
    return y;
}

/* Every light kind, at and across chunk borders (x and z 15/16, -1/0). */
static void lights_at(int (*ground)(int, int))
{
    static const int k_spots[][3] = {
        { 15, 1, 15, }, { 16, 1, 3 }, { -1, 1, 8 }, { 0, 1, -1 }, { -17, 1, -16 },
        { 31, 1, 31 }, { -32, 1, 0 }, { 8, 1, 16 },
    };
    static const int k_kinds[] = { BLOCK_TORCH, BLOCK_LANTERN, BLOCK_LAMP_LIT, BLOCK_JACK_O_LANTERN,
                                   BLOCK_TORCH, BLOCK_RIFT, BLOCK_LAVA, BLOCK_TORCH };
    size_t i;

    for (i = 0; i < sizeof k_kinds / sizeof k_kinds[0]; i++) {
        int x = k_spots[i][0], z = k_spots[i][2];

        world_set(&s_w, x, ground(x, z) + k_spots[i][1], z, k_kinds[i]);
    }
}

static int flat_ground(int x, int z)
{
    (void)x;
    (void)z;
    return 4;
}

static int real_ground(int x, int z)
{
    return top_solid(x, z);
}

static void flat_scene(void)
{
    static const int k_props[] = { BLOCK_SHORT_GRASS, BLOCK_FERN, BLOCK_POPPY, BLOCK_LADDER,
                                   BLOCK_DOOR, BLOCK_RAIL, BLOCK_GLASS, BLOCK_GLASS_PANE,
                                   BLOCK_STONE_SLAB, BLOCK_OAK_STAIRS, BLOCK_OAK_FENCE, BLOCK_SNOW,
                                   BLOCK_COBWEB, BLOCK_SUGAR_CANE, BLOCK_WHEAT, BLOCK_CACTUS };
    int x, y, z;
    size_t i;

    test_world_cleared(&s_w);
    for (x = LO; x < HI; x++)
        for (z = LO; z < HI; z++)
            for (y = 0; y <= 4; y++)
                world_set(&s_w, x, y, z, y == 4 ? BLOCK_GRASS : y == 0 ? BLOCK_STONE : BLOCK_DIRT);
    /* A pool across the x = 16 border and one at the region's edge. */
    for (x = 10; x < 22; x++)
        for (z = 5; z < 10; z++)
            for (y = 3; y <= 4; y++)
                world_set(&s_w, x, y, z, BLOCK_WATER);
    for (z = -8; z < -2; z++)
        world_set(&s_w, LO, 4, z, BLOCK_WATER);
    /* A leaf canopy across the z = 0 border, over open ground. */
    for (x = -6; x < 6; x++)
        for (z = -4; z < 4; z++)
            world_set(&s_w, x, 9 + ((x + z) & 1), z, BLOCK_OAK_LEAVES);
    world_set(&s_w, 0, 5, 0, BLOCK_LOG);
    /* Props along the x = -16 border. */
    for (i = 0; i < sizeof k_props / sizeof k_props[0]; i++)
        world_set(&s_w, -16 - (int)(i & 1), 5, -12 + (int)i, k_props[i]);
    /* A stone roof across the z = 16 border, a torch under it. */
    for (x = 20; x < 30; x++)
        for (z = 10; z < 22; z++)
            world_set(&s_w, x, 8, z, BLOCK_STONE);
    world_set(&s_w, 24, 5, 15, BLOCK_TORCH);
    lights_at(flat_ground);
}

static void real_scene(void)
{
    test_world_small(&s_w, 2026u);
    lights_at(real_ground);
}

/* After a full build: a torch at a border, then a skylight dug through the
 * roof over it, then the torch taken away. */
static void edits(uint32_t *h, bool flat)
{
    uint32_t g[G_COUNT];
    int k, x = 16, z = 16, y = flat ? 8 : top_solid(16, 16);

    for (k = 0; k < 3; k++) {
        if (k == 0) {
            *h = hash_touched(*h, 15, 5, 16);
            world_set(&s_w, 15, flat ? 5 : top_solid(15, 16) + 1, 16, BLOCK_TORCH);
        } else if (k == 1) {
            int d;

            for (d = 0; d < 4 && y - d > 0; d++) {
                *h = hash_touched(*h, x, y - d, z);
                world_set(&s_w, x, y - d, z, BLOCK_AIR);
            }
        } else {
            int ty = flat ? 5 : top_solid(15, 16);

            *h = hash_touched(*h, 15, ty, 16);
            world_set(&s_w, 15, ty, 16, BLOCK_AIR);
        }
        hash_world(g);
        *h = fnv(*h, g, sizeof g);
    }
}

#define GOLD_REAL_WHOLE 0x61e08e22u
#define GOLD_REAL_JOB 0xfd9aebb5u
#define GOLD_REAL_TORCH 0xc5b80475u
#define GOLD_REAL_SKY 0x614ab865u
#define GOLD_REAL_CELLS 0x286b3738u
#define GOLD_REAL_EDITS 0x22ad3acfu
#define GOLD_FLAT_WHOLE 0x17bcf3c6u
#define GOLD_FLAT_JOB 0x10e413cfu
#define GOLD_FLAT_TORCH 0x4d2c5e63u
#define GOLD_FLAT_SKY 0x35fc7215u
#define GOLD_FLAT_CELLS 0xcacd91bfu
#define GOLD_FLAT_EDITS 0x353fd398u

void test_mesh_golden(void)
{
    uint32_t h[G_COUNT], e;

    real_scene();
    hash_world(h);
    CHECK_EQ_INT(s_lit >= 8 && s_shaded >= 4 && s_packed == 16 && s_water > 0, 1);
    CHECK_EQ_INT((int)h[G_WHOLE], (int)GOLD_REAL_WHOLE);
    CHECK_EQ_INT((int)h[G_JOB], (int)GOLD_REAL_JOB);
    CHECK_EQ_INT((int)h[G_TORCH], (int)GOLD_REAL_TORCH);
    CHECK_EQ_INT((int)h[G_SKY], (int)GOLD_REAL_SKY);
    CHECK_EQ_INT((int)h[G_CELLS], (int)GOLD_REAL_CELLS);
    e = 2166136261u;
    edits(&e, false);
    CHECK_EQ_INT((int)e, (int)GOLD_REAL_EDITS);

    /* The same World, reloaded: its chunks sit where the last ones did. */
    flat_scene();
    hash_world(h);
    CHECK_EQ_INT(s_lit >= 8 && s_shaded >= 4 && s_packed == 16 && s_water > 0, 1);
    CHECK_EQ_INT((int)h[G_WHOLE], (int)GOLD_FLAT_WHOLE);
    CHECK_EQ_INT((int)h[G_JOB], (int)GOLD_FLAT_JOB);
    CHECK_EQ_INT((int)h[G_TORCH], (int)GOLD_FLAT_TORCH);
    CHECK_EQ_INT((int)h[G_SKY], (int)GOLD_FLAT_SKY);
    CHECK_EQ_INT((int)h[G_CELLS], (int)GOLD_FLAT_CELLS);
    e = 2166136261u;
    edits(&e, true);
    CHECK_EQ_INT((int)e, (int)GOLD_FLAT_EDITS);
    world_release(&s_w);
}
