#include "block.h"
#include "chunk_mesh_ao.h"
#include "light.h"
#include "light_sky.h"

/* A seen face's corner shadows and light (chunk_mesh.h), moved out of
 * chunk_mesh.c for its length (opt-mesh 12-02). */

/* One step out of each face (FACE_* order). */
static const signed char k_step[FACE_COUNT][3] = {
    { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, -1, 0 }, { 0, 0, 1 }, { 0, 0, -1 },
};

/* The two axes (0 x, 1 y, 2 z) across each face, FACE_* order. */
static const unsigned char k_across[FACE_COUNT][2] = {
    { 1, 2 }, { 1, 2 }, { 0, 2 }, { 0, 2 }, { 0, 1 }, { 0, 1 },
};

/* One step along each axis (0 x, 1 y, 2 z) in the padded cells. */
static const int k_pad_axis[3] = { 1, CHUNK_MESH_PAD * CHUNK_MESH_PAD, CHUNK_MESH_PAD };

static float s_bright[LIGHT_TORCH + 1]; /* light_brightness() of every level */
static float s_sky[LIGHT_SKY + 1];      /* light_sky_brightness() of every level (overnight 11-30) */
static bool s_fast = true;
static long s_fast_faces;

void chunk_mesh_ao_tables(void)
{
    int i;

    for (i = 0; i <= LIGHT_TORCH; i++)
        s_bright[i] = light_brightness(i);
    for (i = 0; i <= LIGHT_SKY; i++)
        s_sky[i] = light_sky_brightness(i);
}

void chunk_mesh_ao_fast(bool on)
{
    s_fast = on;
}

long chunk_mesh_ao_fast_faces(void)
{
    return s_fast_faces;
}

/* OPT-19: is nothing opaque in the eight cells round o, across the face
 * (sa, sb: one step along each of its two axes)? */
static bool open_round(const uint8_t *o, int sa, int sb)
{
    const uint8_t *lo = o - sb, *hi = o + sb;

    return lo[-sa] != PAD_OPAQUE && lo[0] != PAD_OPAQUE && lo[sa] != PAD_OPAQUE && o[-sa] != PAD_OPAQUE &&
           o[sa] != PAD_OPAQUE && hi[-sa] != PAD_OPAQUE && hi[0] != PAD_OPAQUE && hi[sa] != PAD_OPAQUE;
}

/* The fast path: every corner open (no side, no corner cell solid), so
 * each corner's light is the average of all four of its cells, summed in
 * the full path's order (front, side along a, side along b, corner). */
static void face_open(const int out[3], int f, int a, int b, bool lit, bool shaded, unsigned char ao[4],
                      float t[4])
{
    float br[3][3], sk[3][3];
    int i, j, k;

    for (k = 0; k < 4; k++)
        ao[k] = MESH_AO_OPEN;
    if (!lit && !shaded) {
        for (k = 0; k < 4; k++)
            t[k] = 0.0f;
        return;
    }
    for (j = 0; j < 3; j++)
        for (i = 0; i < 3; i++) {
            int p[3] = { out[0], out[1], out[2] };

            p[a] += i - 1;
            p[b] += j - 1;
            br[j][i] = lit ? s_bright[light_level(p[0], p[1], p[2])] : 0.0f;
            sk[j][i] = shaded ? s_sky[light_sky_level(p[0], p[1], p[2])] : 1.0f;
        }
    for (k = 0; k < 4; k++) {
        const signed char *q = mesh_face_corner(f, k);
        int da = q[a] ? 2 : 0, db = q[b] ? 2 : 0;
        float sum = br[1][1] + br[1][da] + br[db][1] + br[db][da];
        float ssum = sk[1][1] + sk[1][da] + sk[db][1] + sk[db][da];

        t[k] = shaded ? light_vertex_t(sum / 4.0f, ssum / 4.0f) : sum / 4.0f;
    }
}

/* The corner shadow levels and light t (chunk_mesh.h) of face f of the
 * block at local (x, y, z), corners in mesh_face_corner() order; torch
 * light only when lit (light_build() found a torch), else 0; sky light
 * (overnight 11-30: lighting) only when shaded (light_sky_build() found a
 * cell under the open sky's full level), else full. Each corner averages
 * both over the same cells. o is the face's own neighbour in s_pad. */
void chunk_mesh_face_ao(const uint8_t *o, int x, int y, int z, int f, bool lit, bool shaded,
                        unsigned char ao[4], float t[4])
{
    int out[3] = { x + k_step[f][0], y + k_step[f][1], z + k_step[f][2] };
    int a = k_across[f][0], b = k_across[f][1], i, j, k;
    int sa = k_pad_axis[a], sb = k_pad_axis[b];
    bool solid[3][3]; /* the layer outside the face, [b step + 1][a step + 1]: opaque? */
    float br[3][3];   /* its cells' torch brightness, when lit */
    float sk[3][3];   /* and sky brightness, when shaded */

    if (s_fast && open_round(o, sa, sb)) {
        s_fast_faces++;
        face_open(out, f, a, b, lit, shaded, ao, t);
        return;
    }
    for (j = 0; j < 3; j++)
        for (i = 0; i < 3; i++) {
            solid[j][i] = (i != 1 || j != 1) && o[(i - 1) * sa + (j - 1) * sb] == PAD_OPAQUE;
            if (lit || shaded) {
                int p[3] = { out[0], out[1], out[2] };

                p[a] += i - 1;
                p[b] += j - 1;
                br[j][i] = lit ? s_bright[light_level(p[0], p[1], p[2])] : 0.0f;
                sk[j][i] = shaded ? s_sky[light_sky_level(p[0], p[1], p[2])] : 1.0f;
            }
        }
    for (k = 0; k < 4; k++) {
        const signed char *q = mesh_face_corner(f, k);
        int da = q[a] ? 2 : 0, db = q[b] ? 2 : 0;
        int s1 = solid[1][da], s2 = solid[db][1], cr = solid[db][da];
        float sum, ssum;
        int n = 1;

        ao[k] = (unsigned char)((s1 && s2) ? 0 : MESH_AO_OPEN - s1 - s2 - cr);
        if (!lit && !shaded) {
            t[k] = 0.0f;
            continue;
        }
        sum = br[1][1];
        ssum = sk[1][1];
        if (!s1) {
            sum += br[1][da];
            ssum += sk[1][da];
            n++;
        }
        if (!s2) {
            sum += br[db][1];
            ssum += sk[db][1];
            n++;
        }
        if (!(s1 && s2) && !cr) {
            sum += br[db][da];
            ssum += sk[db][da];
            n++;
        }
        t[k] = shaded ? light_vertex_t(sum / (float)n, ssum / (float)n) : sum / (float)n;
    }
}

/* The light t of a block drawn in its own cell (a plant, ladder, door, bed,
 * rail or shaped block): that cell's torch and sky light (overnight 11-30:
 * lighting). */
float chunk_mesh_cell_t(int x, int y, int z, bool lit, bool shaded)
{
    float torch = lit ? s_bright[light_level(x, y, z)] : 0.0f;

    return shaded ? light_vertex_t(torch, s_sky[light_sky_level(x, y, z)]) : torch;
}
