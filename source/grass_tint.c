#include <stdbool.h>
#include <stddef.h>

#include "biome.h"
#include "grass_tint.h"

/* Softened grass colours (grass_tint.h). */

#define RIM GRASS_TINT_REACH
#define SIDE (CHUNK_SIZE + 2 * RIM)
#define CORNERS (CHUNK_SIZE + 1)

static const signed char k_nb_at[3][3] = {
    { NB_NEG_X_NEG_Z, NB_NEG_Z, NB_POS_X_NEG_Z },
    { NB_NEG_X, -1, NB_POS_X },
    { NB_NEG_X_POS_Z, NB_POS_Z, NB_POS_X_POS_Z },
};

static float s_rgb[BIOME_COUNT][3];
static bool s_have;
static uint8_t s_biome[SIDE][SIDE]; /* the columns round the chunk too */
static bool s_one;                  /* all of s_biome the same */
static bool s_ready;                /* s_corner worked out for s_biome */
static float s_corner[CORNERS][CORNERS][3];

static int clamp_in(int v)
{
    return v < 0 ? 0 : v >= CHUNK_SIZE ? CHUNK_SIZE - 1 : v;
}

static uint8_t biome_at(const Chunk *c, const Chunk *const nb[NB_COUNT], int x, int z)
{
    int dx = x < 0 ? -1 : x >= CHUNK_SIZE ? 1 : 0, dz = z < 0 ? -1 : z >= CHUNK_SIZE ? 1 : 0;
    const Chunk *o = c;
    uint8_t b;

    if (dx != 0 || dz != 0)
        o = nb != NULL ? nb[k_nb_at[dz + 1][dx + 1]] : NULL;
    b = o != NULL ? o->biome[z - dz * CHUNK_SIZE][x - dx * CHUNK_SIZE] : c->biome[clamp_in(z)][clamp_in(x)];
    return b < BIOME_COUNT ? b : 0;
}

void grass_tint_start(const Chunk *c, const Chunk *const nb[NB_COUNT])
{
    int i, x, z;

    if (!s_have) {
        for (i = 0; i < BIOME_COUNT; i++)
            biome_grass_rgb(i, s_rgb[i]);
        s_have = true;
    }
    s_one = true;
    s_ready = false;
    for (z = 0; z < SIDE; z++)
        for (x = 0; x < SIDE; x++) {
            bool in = x >= RIM && x < RIM + CHUNK_SIZE && z >= RIM && z < RIM + CHUNK_SIZE;
            uint8_t b = in ? c->biome[z - RIM][x - RIM] : biome_at(c, nb, x - RIM, z - RIM);

            s_biome[z][x] = b < BIOME_COUNT ? b : 0;
            s_one = s_one && s_biome[z][x] == s_biome[0][0];
        }
}

/* Every corner's colour: the mean of the 2 RIM by 2 RIM columns round it. */
static void corners(void)
{
    int x, z, i, j, k;

    for (z = 0; z < CORNERS; z++)
        for (x = 0; x < CORNERS; x++) {
            float sum[3] = { 0.0f, 0.0f, 0.0f };

            for (j = 0; j < 2 * RIM; j++)
                for (i = 0; i < 2 * RIM; i++)
                    for (k = 0; k < 3; k++)
                        sum[k] += s_rgb[s_biome[z + j][x + i]][k];
            for (k = 0; k < 3; k++)
                s_corner[z][x][k] = sum[k] * (1.0f / (float)(4 * RIM * RIM));
        }
    s_ready = true;
}

void grass_tint_corner(int x, int z, float rgb[3])
{
    const float *from = s_rgb[s_biome[0][0]];
    int k;

    if (!s_one) {
        if (!s_ready)
            corners();
        from = s_corner[z][x];
    }
    for (k = 0; k < 3; k++)
        rgb[k] = from[k];
}

void grass_tint_face(MeshVertex v[MESH_FACE_VERTS], float wx, float wz, int x, int z)
{
    int i;

    for (i = 0; i < MESH_FACE_VERTS; i++) {
        float rgb[3];

        grass_tint_corner(x + (v[i].x > wx + 0.5f), z + (v[i].z > wz + 0.5f), rgb);
        v[i].r *= rgb[0];
        v[i].g *= rgb[1];
        v[i].b *= rgb[2];
    }
}
