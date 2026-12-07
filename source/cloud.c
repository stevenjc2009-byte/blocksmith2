#include <math.h>
#include <stdint.h>
#include <string.h>

#include "block.h"
#include "blocktex.h"
#include "cloud.h"

/* A cell is cloud where its own random value, counted twice, plus its four
 * neighbours' is over CLOUD_LEVEL of the most it could be: the neighbours
 * pull it towards their mood, so clouds come in clumps, not a speckle. */
#define CLOUD_LEVEL 0.56f

static const float k_shade[FACE_COUNT] = { 0.9f, 0.9f, 1.0f, 0.8f, 0.9f, 0.9f };

static uint32_t wrap(int i)
{
    i %= CLOUD_PERIOD;
    return (uint32_t)(i < 0 ? i + CLOUD_PERIOD : i);
}

/* 0 up to (not including) 1, fixed for each cell of the pattern. */
static float value(int i, int j)
{
    uint32_t h = wrap(i) * 0x8DA6B343u ^ wrap(j) * 0xD8163841u ^ 0x3C6EF372u;

    h ^= h >> 13;
    h *= 0x5BD1E995u;
    h ^= h >> 15;
    return (float)(h >> 8) / 16777216.0f;
}

static bool worked_out(int i, int j)
{
    float v = 2.0f * value(i, j) + value(i - 1, j) + value(i + 1, j) + value(i, j - 1) +
              value(i, j + 1);

    return v > 6.0f * CLOUD_LEVEL;
}

/* The whole pattern, one bit a cell, worked out at the first call (fix
 * batch, problem 9: the six hashes a cell took were most of the clouds'
 * time each frame). */
static uint32_t s_rows[CLOUD_PERIOD][(CLOUD_PERIOD + 31) / 32];
static bool s_rows_ready;

bool cloud_at(int i, int j)
{
    uint32_t a = wrap(i), b = wrap(j);

    if (!s_rows_ready) {
        int x, y;

        for (y = 0; y < CLOUD_PERIOD; y++)
            for (x = 0; x < CLOUD_PERIOD; x++)
                if (worked_out(x, y))
                    s_rows[y][x >> 5] |= 1u << (x & 31);
        s_rows_ready = true;
    }
    return s_rows[b][a >> 5] >> (a & 31) & 1u;
}

float cloud_cover(float px, float pz)
{
    float u = px / (float)CLOUD_CELL - 0.5f, v = pz / (float)CLOUD_CELL - 0.5f;
    float fu = floorf(u), fv = floorf(v), a = u - fu, b = v - fv;
    int i = (int)fu, j = (int)fv;

    return (1.0f - b) * ((1.0f - a) * (float)cloud_at(i, j) + a * (float)cloud_at(i + 1, j)) +
           b * ((1.0f - a) * (float)cloud_at(i, j + 1) + a * (float)cloud_at(i + 1, j + 1));
}

float cloud_shadow(float px, float pz)
{
    return 1.0f - CLOUD_SHADOW * cloud_cover(px, pz);
}

float cloud_shift(float t)
{
    return t * (float)(CLOUD_PERIOD * CLOUD_CELL);
}

/* One face of the slab whose low corner is (x, CLOUD_Y, z): the face's
 * corners as mesh.c's (mesh_face_corner()), stretched to CLOUD_CELL across
 * and CLOUD_THICK up, the whole tile on it. */
static void slab_face(MeshVertex out[MESH_FACE_VERTS], float x, float z, int face)
{
    static const unsigned char k_order[MESH_FACE_VERTS] = { 0, 1, 2, 0, 2, 3 };
    float uv[4];
    int i;

    blocktex_tile_uv(TILE_CLOUD, uv);
    for (i = 0; i < MESH_FACE_VERTS; i++) {
        int c = k_order[i];
        const signed char *p = mesh_face_corner(face, c);
        MeshVertex *v = &out[i];

        v->x = x + (float)(p[0] * CLOUD_CELL);
        v->y = CLOUD_Y + (float)p[1] * CLOUD_THICK;
        v->z = z + (float)(p[2] * CLOUD_CELL);
        v->u = (c == 0 || c == 3) ? uv[0] : uv[2];
        v->v = (c < 2) ? uv[1] : uv[3];
        v->r = v->g = v->b = k_shade[face];
        v->t = 0.0f;
    }
}

/* The four side faces and the cell next door across each. */
static const struct {
    int face, di, dj;
} k_sides[4] = {
    { FACE_POS_X, 1, 0 }, { FACE_NEG_X, -1, 0 }, { FACE_POS_Z, 0, 1 }, { FACE_NEG_Z, 0, -1 },
};

void cloud_cells(float px, float ez, CloudCells *out)
{
    int i0 = (int)floorf((px - CLOUD_RADIUS) / CLOUD_CELL);
    int i1 = (int)floorf((px + CLOUD_RADIUS) / CLOUD_CELL);
    int j0 = (int)floorf((ez - CLOUD_RADIUS) / CLOUD_CELL);
    int j1 = (int)floorf((ez + CLOUD_RADIUS) / CLOUD_CELL);
    int i, j;

    memset(out, 0, sizeof *out);
    out->i0 = i0;
    out->j0 = j0;
    if (i1 > i0 + CLOUD_SPAN - 1) /* never: CLOUD_SPAN has room to spare */
        i1 = i0 + CLOUD_SPAN - 1;
    if (j1 > j0 + CLOUD_SPAN - 1)
        j1 = j0 + CLOUD_SPAN - 1;
    for (j = j0; j <= j1; j++) {
        for (i = i0; i <= i1; i++) {
            float x0 = (float)(i * CLOUD_CELL), z0 = (float)(j * CLOUD_CELL);
            /* The nearest point of the cell to the eye, across the ground. */
            float dx = fminf(fmaxf(px, x0), x0 + CLOUD_CELL) - px;
            float dz = fminf(fmaxf(ez, z0), z0 + CLOUD_CELL) - ez;
            int bit = (j - j0) * CLOUD_SPAN + (i - i0);

            if (cloud_at(i, j) && dx * dx + dz * dz <= CLOUD_RADIUS * CLOUD_RADIUS)
                out->bits[bit >> 5] |= 1u << (bit & 31);
        }
    }
}

int cloud_build(float ex, float ez, float t, MeshVertex out[CLOUD_VERTS_MAX])
{
    float shift = cloud_shift(t);
    CloudCells cells;
    int a, b, k, n = 0;

    cloud_cells(ex - shift, ez, &cells); /* the eye in the pattern, before the drift */
    for (b = 0; b < CLOUD_SPAN; b++) {
        for (a = 0; a < CLOUD_SPAN; a++) {
            int i = cells.i0 + a, j = cells.j0 + b, bit = b * CLOUD_SPAN + a;
            float x0 = (float)(i * CLOUD_CELL), z0 = (float)(j * CLOUD_CELL);

            if (!(cells.bits[bit >> 5] >> (bit & 31) & 1u))
                continue;
            if (n + 6 * MESH_FACE_VERTS > CLOUD_VERTS_MAX)
                return n; /* never, by the PC tests; a whole cell or none */
            slab_face(out + n, x0 + shift, z0, FACE_NEG_Y);
            n += MESH_FACE_VERTS;
            slab_face(out + n, x0 + shift, z0, FACE_POS_Y);
            n += MESH_FACE_VERTS;
            for (k = 0; k < 4; k++) {
                if (cloud_at(i + k_sides[k].di, j + k_sides[k].dj))
                    continue;
                slab_face(out + n, x0 + shift, z0, k_sides[k].face);
                n += MESH_FACE_VERTS;
            }
        }
    }
    return n;
}
