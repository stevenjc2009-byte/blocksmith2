#include <math.h>
#include <string.h>

#include "biome.h"
#include "block.h"
#include "chunk_mesh.h"
#include "grass_tint.h"
#include "test.h"
#include "test_grass.h"

/* Grass colours fade where biomes meet (grass_tint.h). */

static Chunk s_c, s_e, s_s, s_se;
static MeshVertex s_out[CHUNK_SIZE * CHUNK_SIZE * MESH_FACE_VERTS * 4];

static void fill(Chunk *c, int biome)
{
    chunk_clear(c);
    memset(c->biome, biome, sizeof c->biome);
}

static int same(const float a[3], const float b[3])
{
    return fabsf(a[0] - b[0]) < 0.0005f && fabsf(a[1] - b[1]) < 0.0005f && fabsf(a[2] - b[2]) < 0.0005f;
}

/* One biome: every corner is exactly its colour, rim missing or not. */
static void one_biome(void)
{
    const Chunk *nb[NB_COUNT] = { 0 };
    float want[3], got[3];
    int x, z, bad = 0;

    fill(&s_c, BIOME_SAVANNA);
    fill(&s_e, BIOME_SAVANNA);
    biome_grass_rgb(BIOME_SAVANNA, want);
    nb[NB_POS_X] = &s_e;
    grass_tint_start(&s_c, nb);
    for (z = 0; z <= CHUNK_SIZE; z++)
        for (x = 0; x <= CHUNK_SIZE; x++) {
            grass_tint_corner(x, z, got);
            bad += memcmp(got, want, sizeof got) != 0;
        }
    CHECK_EQ_INT(bad, 0);
}

/* Swamp west of x = 8, savanna east: far away each its own colour, half and
 * half on the border, a steady fade between. */
static void fade(void)
{
    float a[3], b[3], mid[3], got[3], last = -1.0f;
    int x, z, k, steady = 1;

    fill(&s_c, BIOME_SAVANNA);
    for (z = 0; z < CHUNK_SIZE; z++)
        for (x = 0; x < 8; x++)
            s_c.biome[z][x] = BIOME_SWAMP;
    biome_grass_rgb(BIOME_SWAMP, a);
    biome_grass_rgb(BIOME_SAVANNA, b);
    for (k = 0; k < 3; k++)
        mid[k] = (a[k] + b[k]) * 0.5f;
    grass_tint_start(&s_c, NULL);
    grass_tint_corner(8 - GRASS_TINT_REACH, 5, got);
    CHECK_EQ_INT(same(got, a), 1);
    grass_tint_corner(8 + GRASS_TINT_REACH, 5, got);
    CHECK_EQ_INT(same(got, b), 1);
    grass_tint_corner(8, 5, got);
    CHECK_EQ_INT(same(got, mid), 1);
    for (x = 8 - GRASS_TINT_REACH; x <= 8 + GRASS_TINT_REACH; x++) {
        grass_tint_corner(x, 5, got);
        steady = steady && (got[0] - a[0]) / (b[0] - a[0]) > last;
        last = (got[0] - a[0]) / (b[0] - a[0]);
    }
    CHECK_EQ_INT(steady, 1);
    /* No neighbour: the edge column goes on, so the rim is plain. */
    grass_tint_corner(0, 0, got);
    CHECK_EQ_INT(same(got, a), 1);
}

/* Four chunks of four biomes meeting: each gives the shared corner, and the
 * corners along a shared side, the same colour. */
static void no_seam(void)
{
    const Chunk *nc[NB_COUNT] = { 0 }, *ne[NB_COUNT] = { 0 }, *ns[NB_COUNT] = { 0 }, *nse[NB_COUNT] = { 0 };
    float at[4][3], side[CHUNK_SIZE + 1][3], got[3], want[3] = { 0, 0, 0 }, g[3];
    static const int k_four[4] = { BIOME_SWAMP, BIOME_SAVANNA, BIOME_FOREST, BIOME_PLAINS };
    int z, k, i, bad = 0;

    fill(&s_c, k_four[0]);
    fill(&s_e, k_four[1]);
    fill(&s_s, k_four[2]);
    fill(&s_se, k_four[3]);
    nc[NB_POS_X] = &s_e;
    nc[NB_POS_Z] = &s_s;
    nc[NB_POS_X_POS_Z] = &s_se;
    ne[NB_NEG_X] = &s_c;
    ne[NB_POS_Z] = &s_se;
    ne[NB_NEG_X_POS_Z] = &s_s;
    ns[NB_NEG_Z] = &s_c;
    ns[NB_POS_X] = &s_se;
    ns[NB_POS_X_NEG_Z] = &s_e;
    nse[NB_NEG_X] = &s_s;
    nse[NB_NEG_Z] = &s_e;
    nse[NB_NEG_X_NEG_Z] = &s_c;
    grass_tint_start(&s_c, nc);
    grass_tint_corner(CHUNK_SIZE, CHUNK_SIZE, at[0]);
    for (z = 0; z <= CHUNK_SIZE; z++)
        grass_tint_corner(CHUNK_SIZE, z, side[z]);
    grass_tint_start(&s_e, ne);
    grass_tint_corner(0, CHUNK_SIZE, at[1]);
    for (z = GRASS_TINT_REACH; z <= CHUNK_SIZE; z++) { /* the north rim is unloaded: clamped */
        grass_tint_corner(0, z, got);
        bad += !same(got, side[z]);
    }
    CHECK_EQ_INT(bad, 0);
    grass_tint_start(&s_s, ns);
    grass_tint_corner(CHUNK_SIZE, 0, at[2]);
    grass_tint_start(&s_se, nse);
    grass_tint_corner(0, 0, at[3]);
    for (i = 0; i < 4; i++) {
        biome_grass_rgb(k_four[i], g);
        for (k = 0; k < 3; k++)
            want[k] += g[k] * 0.25f;
    }
    for (i = 0; i < 4; i++)
        CHECK_EQ_INT(same(at[i], want), 1);
}

/* The mesh takes each corner's colour at its own place, at world offsets. */
static void in_the_mesh(void)
{
    int x, z, i, n, tops = 0, bad = 0;

    fill(&s_c, BIOME_SAVANNA);
    for (z = 0; z < CHUNK_SIZE; z++)
        for (x = 0; x < CHUNK_SIZE; x++) {
            s_c.blocks[40][z][x] = BLOCK_GRASS;
            if (x + z < 15)
                s_c.biome[z][x] = BIOME_SWAMP;
        }
    n = chunk_mesh_build(&s_c, NULL, -48.0f, 160.0f, s_out, (int)(sizeof s_out / sizeof s_out[0]));
    CHECK_EQ_INT(n > 0, 1);
    grass_tint_start(&s_c, NULL);
    for (i = 0; i < n; i += MESH_FACE_VERTS) {
        int k, top = 1;

        for (k = 0; k < MESH_FACE_VERTS; k++)
            top = top && s_out[i + k].y > 40.9f;
        if (!top)
            continue;
        tops++;
        for (k = 0; k < MESH_FACE_VERTS; k++) {
            const MeshVertex *v = &s_out[i + k];
            float c[3], got[3] = { v->r, v->g, v->b };

            grass_tint_corner((int)(v->x + 48.5f), (int)(v->z - 160.0f + 0.5f), c);
            bad += !same(got, c); /* an open top: shade 1, no corner shadow */
        }
    }
    CHECK_EQ_INT(tops, CHUNK_SIZE * CHUNK_SIZE);
    CHECK_EQ_INT(bad, 0);
}

/* The grass colour of a top's corners (grass_tint.h), the slow way: the mean
 * of the 4x4 columns round each; one not loaded counts as this chunk's nearest. */
void test_ref_grass_at(const World *w, MeshVertex *v, int cx, int cz)
{
    int q, i, j, k;

    for (q = 0; q < MESH_FACE_VERTS; q++) {
        float sum[3] = { 0.0f, 0.0f, 0.0f };

        for (j = -2; j < 2; j++)
            for (i = -2; i < 2; i++) {
                int x = (int)floorf(v[q].x) + i, z = (int)floorf(v[q].z) + j;
                const Chunk *c = world_chunk(w, x >> 4, z >> 4);
                float rgb[3];

                if (c == NULL) {
                    x = x < cx * 16 ? cx * 16 : x > cx * 16 + 15 ? cx * 16 + 15 : x;
                    z = z < cz * 16 ? cz * 16 : z > cz * 16 + 15 ? cz * 16 + 15 : z;
                    c = world_chunk(w, cx, cz);
                }
                biome_grass_rgb(c->biome[z & 15][x & 15], rgb);
                for (k = 0; k < 3; k++)
                    sum[k] += rgb[k] / 16.0f;
            }
        v[q].r *= sum[0];
        v[q].g *= sum[1];
        v[q].b *= sum[2];
    }
}

void test_ref_near_rgb(MeshVertex *got, const MeshVertex *ref, int n)
{
    int i;

    for (i = 0; i < n; i++)
        if (fabsf(got[i].r - ref[i].r) + fabsf(got[i].g - ref[i].g) + fabsf(got[i].b - ref[i].b) < 0.0005f) {
            got[i].r = ref[i].r;
            got[i].g = ref[i].g;
            got[i].b = ref[i].b;
        }
}

void test_grass_tint(void)
{
    one_biome();
    fade();
    no_seam();
    in_the_mesh();
}
