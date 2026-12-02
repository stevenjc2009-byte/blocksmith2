#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "biome.h"
#include "block.h"
#include "chunk.h"
#include "light.h"
#include "light_sky.h"
#include "mesh.h"
#include "mesh_pack.h"
#include "test.h"
#include "water.h"
#include "water_mesh.h"
#include "world.h"

/* OPT-12 (12-02): the packed water the game draws, against the unpacked
 * water_mesh_build(): the same faces in the same order (the blended
 * picture depends on it), every corner in its place and at its height,
 * lit, coloured and shown alike; chunks side by side still meet. */

#define YLO 6
#define YHI 12
#define MAX_FACES 10000

static World s_w;
static float s_off_y, s_off_uv, s_off_rgb, s_off_t; /* the most any part moved */
static int s_faces, s_lit, s_dark, s_sloped;
/* The packed height + 1 of the water at a chunk border's corners, by cell,
 * z and the chunk it was written for; 0 unseen. */
static int s_seam[WORLD_HEIGHT][CHUNK_SIZE + 1][2];

static void most(float *m, float d)
{
    if (fabsf(d) > *m)
        *m = fabsf(d);
}

/* Chunk (cx, cz)'s water both ways. */
static void both(int cx, int cz)
{
    static const int k_corner[MESH_QUAD_VERTS] = { 0, 1, 2, 5 };
    const Chunk *c = world_chunk(&s_w, cx, cz), *nb[NB_COUNT];
    float ox = (float)(cx * CHUNK_SIZE), oz = (float)(cz * CHUNK_SIZE);
    int f, k, n, place = 0, light = 0;
    MeshVertex *v;
    PackedVertex *p;

    world_neighbours(&s_w, cx, cz, nb);
    f = water_mesh_count(c, nb);
    if (f == 0)
        return;
    v = malloc((size_t)f * MESH_FACE_VERTS * sizeof *v);
    p = malloc((size_t)f * MESH_QUAD_VERTS * sizeof *p);
    CHECK_EQ_INT(water_mesh_build(c, nb, ox, oz, v, f * MESH_FACE_VERTS), f * MESH_FACE_VERTS);
    CHECK_EQ_INT(water_mesh_packed(c, nb, p, f - 1), -1); /* never past its room */
    CHECK_EQ_INT(water_mesh_packed(c, nb, p, f), f);
    for (n = 0; n < f; n++)
        for (k = 0; k < MESH_QUAD_VERTS; k++) {
            const MeshVertex *a = &v[n * MESH_FACE_VERTS + k_corner[k]];
            float torch = a->t - 2.0f * floorf(a->t / 2.0f);
            MeshVertex b;

            mesh_unpack(&p[n * MESH_QUAD_VERTS + k], ox, oz, &b);
            place += a->x != b.x || a->z != b.z;                      /* to the bit */
            place += a->y - floorf(a->y) == WATER_TOP && a->y != b.y; /* still water too */
            place += a->y == floorf(a->y) && a->y != b.y;             /* and whole cells */
            s_sloped += a->y != b.y;
            most(&s_off_y, a->y - b.y);
            most(&s_off_uv, a->u - b.u);
            most(&s_off_uv, a->v - b.v);
            most(&s_off_t, a->t - b.t);
            light += floorf(a->t / 2.0f) != floorf(b.t / 2.0f); /* the sky's darkness, exact */
            light += torch == 0.0f && a->t != b.t;
            s_lit += torch > 0.0f;
            s_dark += a->t >= 2.0f;
            most(&s_off_rgb, a->r - b.r);
            most(&s_off_rgb, a->g - b.g);
            most(&s_off_rgb, a->b - b.b);
        }
    CHECK_EQ_INT(place, 0);
    CHECK_EQ_INT(light, 0);
    s_faces += f;
    free(v);
    free(p);
}

static void generated(void)
{
    static const uint32_t k_seeds[2] = { 2026u, 77u };
    int s, cx, cz, x, z, y;

    for (s = 0; s < 2; s++) {
        world_init(&s_w, k_seeds[s]);
        for (cz = -4; cz <= 4; cz++)
            for (cx = -4; cx <= 4; cx++)
                world_load(&s_w, cx, cz);
        /* Torches and roofs by the water, so some is lit and some dark. */
        for (z = -48; z < 48; z += 3)
            for (x = -48; x < 48; x += 7)
                for (y = WORLD_HEIGHT - 6; y > 0; y--)
                    if (block_is_water(world_get(&s_w, x, y, z))) {
                        if (world_get(&s_w, x, y + 1, z) == BLOCK_AIR)
                            world_set(&s_w, x, y + 1, z, (x + z) % 2 ? BLOCK_TORCH : BLOCK_STONE);
                        break;
                    }
        for (cz = -3; cz <= 3; cz++)
            for (cx = -3; cx <= 3; cx++)
                both(cx, cz);
    }
}

/* Flowing water of every level at random over a chunk border, in every
 * biome: heights that sit on no 128th, and the border's corners alike from
 * both sides. */
static void flowing(void)
{
    int x, y, z, b, side, i, n, f, meet = 0, apart = 0;
    unsigned rng = 5;
    PackedVertex *p = malloc(MAX_FACES * MESH_QUAD_VERTS * sizeof *p);

    world_init(&s_w, 1u);
    for (z = -1; z <= 1; z++)
        for (x = -2; x <= 1; x++) {
            world_load(&s_w, x, z);
            chunk_clear(test_slot_chunk(&s_w, x, z));
        }
    for (y = YLO; y < YHI; y += 2) /* air between, so the tops show */
        for (z = 0; z < CHUNK_SIZE; z++)
            for (x = -CHUNK_SIZE; x < CHUNK_SIZE; x++) {
                int r;

                rng = rng * 1103515245u + 12345u;
                r = (int)(rng >> 16) % 100;
                if (r < 45)
                    world_set(&s_w, x, y, z, BLOCK_FLOW_1 + r % (WATER_LEVEL_MAX + 1));
                else if (r < 70)
                    world_set(&s_w, x, y, z, r < 60 ? BLOCK_STONE : BLOCK_WATER);
            }
    for (b = 0; b < BIOME_COUNT; b++) {
        memset(test_slot_chunk(&s_w, -1, 0)->biome, b, sizeof test_slot_chunk(&s_w, -1, 0)->biome);
        memset(test_slot_chunk(&s_w, 0, 0)->biome, b, sizeof test_slot_chunk(&s_w, 0, 0)->biome);
        both(-1, 0);
        both(0, 0);
    }
    memset(s_seam, 0, sizeof s_seam);
    for (side = 0; side < 2; side++) {
        const Chunk *nb[NB_COUNT], *c = world_chunk(&s_w, side - 1, 0);

        world_neighbours(&s_w, side - 1, 0, nb);
        f = water_mesh_packed(c, nb, p, MAX_FACES);
        CHECK_EQ_INT(f > 0, 1);
        for (n = 0; n < f * MESH_QUAD_VERTS; n++) {
            i = p[n].y / 128;
            if (p[n].x == (side ? 0 : CHUNK_SIZE * 128) && p[n].y % 128) /* a lowered top */
                s_seam[i][p[n].z / 128][side] = p[n].y + 1;
        }
    }
    for (y = YLO; y < YHI; y++)
        for (z = 0; z <= CHUNK_SIZE; z++)
            if (s_seam[y][z][0] && s_seam[y][z][1]) {
                meet++;
                apart += s_seam[y][z][0] != s_seam[y][z][1];
            }
    CHECK_EQ_INT(meet > 20, 1);
    CHECK_EQ_INT(apart, 0);
    free(p);
}

void test_water_pack(void)
{
    s_faces = s_lit = s_dark = s_sloped = 0;
    s_off_y = s_off_uv = s_off_rgb = s_off_t = 0.0f;
    generated();
    flowing();
    CHECK_EQ_INT(s_faces > 10000, 1);
    CHECK_EQ_INT(s_lit > 1000 && s_dark > 1000 && s_sloped > 1000, 1);
    CHECK_EQ_INT(s_off_y <= 1.0f / 256.0f + 1e-5f, 1);
    CHECK_EQ_INT(s_off_uv <= 1.0f / 32768.0f + 1e-7f, 1);
    CHECK_EQ_INT(s_off_rgb <= 0.5f / 255.0f + 1e-6f, 1); /* less than a step of the screen's colours */
    CHECK_EQ_INT(s_off_t <= 1.0f / 256.0f + 1e-6f, 1);
    CHECK_EQ_INT((int)sizeof(PackedVertex) * MESH_QUAD_VERTS, 64); /* a face; 216 before */
    printf("     (water pack: %d faces, %d lit and %d dark corners; off by y %.5f uv %.7f rgb %.5f t %.5f)\n",
           s_faces, s_lit, s_dark, s_off_y, s_off_uv, s_off_rgb, s_off_t);
}
