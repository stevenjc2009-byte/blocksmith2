#include <stdlib.h>
#include <string.h>

#include "block.h"
#include "chunk_layers.h"
#include "light.h"
#include "light_sky.h"
#include "mesh_bands.h"
#include "meshes_build.h"
#include "view_cull.h"

/* OPT-4 (12-06): a chunk's blocks' mesh in 16-high bands (mesh_bands.h). */

static int down_band(int y)
{
    if (y <= 0)
        return 0;
    return y / MESH_BAND_ROWS * MESH_BAND_ROWS;
}

static int up_band(int y)
{
    if (y >= WORLD_HEIGHT)
        return WORLD_HEIGHT;
    return (y + MESH_BAND_ROWS - 1) / MESH_BAND_ROWS * MESH_BAND_ROWS;
}

void mesh_bands_rows(const World *w, int x, int y, int z, int rows[2])
{
    int lo = y - 1 - LIGHT_REACH - 1, under = y - 1;

    /* the cells under it that see the sky through it, or not: down to the
     * first opaque block (light_sky.h); light spills from the lowest */
    while (under >= 0 && !block_opaque(world_get(w, x, under, z)))
        under--;
    if (under + 1 - LIGHT_SKY_REACH - 1 < lo)
        lo = under + 1 - LIGHT_SKY_REACH - 1;
    rows[0] = down_band(lo);
    rows[1] = up_band(y + 1 + LIGHT_REACH + 1 + 1);
}

bool mesh_bands_run(const int band[MESH_BANDS + 1], const Mat4 *mvp, int cx, int cz, int *first,
                    int *faces)
{
    float lo[3], hi[3];
    int b, b0 = -1, b1 = -1;

    lo[0] = (float)(cx * CHUNK_SIZE) - VIEW_CULL_MARGIN;
    lo[2] = (float)(cz * CHUNK_SIZE) - VIEW_CULL_MARGIN;
    hi[0] = (float)(cx * CHUNK_SIZE + CHUNK_SIZE) + VIEW_CULL_MARGIN;
    hi[2] = (float)(cz * CHUNK_SIZE + CHUNK_SIZE) + VIEW_CULL_MARGIN;
    for (b = 0; b < MESH_BANDS; b++) {
        if (band[b + 1] == band[b])
            continue; /* no faces */
        lo[1] = (float)(b * MESH_BAND_ROWS) - VIEW_CULL_MARGIN;
        hi[1] = (float)(b * MESH_BAND_ROWS + MESH_BAND_ROWS) + VIEW_CULL_MARGIN;
        if (!view_cull_box_seen(mvp, lo, hi))
            continue;
        if (b0 < 0)
            b0 = b;
        b1 = b;
    }
    if (b0 < 0)
        return false;
    *first = band[b0];
    *faces = band[b1 + 1] - band[b0];
    return true;
}

int mesh_bands_build(const Chunk *c, const Chunk *const nb[NB_COUNT], int cx, int cz, const int rows[2],
                     PackedVertex **out, int *faces, int count[MESH_BANDS])
{
    float ox = (float)(cx * CHUNK_SIZE), oz = (float)(cz * CHUNK_SIZE);
    int lo, hi, rl, rh, b, all, n, at = 0;
    MeshVertex *v;

    *out = NULL;
    *faces = 0;
    memset(count, 0, MESH_BANDS * sizeof *count);
    chunk_face_layers(c, nb, &lo, &hi);
    rl = rows[0] > lo ? rows[0] : lo;
    rh = rows[1] < hi ? rows[1] : hi;
    if (rl >= rh)
        return MESHES_BUILT;
    light_forget(); /* the blocks changed */
    light_sky_forget();
    light_build(c, nb, rl - 1, rh);
    light_sky_build(c, nb, rl - 1, rh);
    all = chunk_mesh_count_rows(c, nb, rl, rh);
    if (all == 0)
        return MESHES_BUILT;
    v = malloc((size_t)all * MESH_FACE_VERTS * sizeof *v);
    *out = malloc((size_t)all * MESH_QUAD_VERTS * sizeof **out);
    if (!v || !*out) {
        free(v);
        free(*out);
        *out = NULL;
        return MESHES_NO_ROOM;
    }
    for (b = rows[0] / MESH_BAND_ROWS; b * MESH_BAND_ROWS < rows[1]; b++) {
        int y0 = b * MESH_BAND_ROWS > rl ? b * MESH_BAND_ROWS : rl;
        int y1 = b * MESH_BAND_ROWS + MESH_BAND_ROWS < rh ? b * MESH_BAND_ROWS + MESH_BAND_ROWS : rh;

        if (y0 >= y1)
            continue;
        n = chunk_mesh_build_rows(c, nb, ox, oz, v + at * MESH_FACE_VERTS, (all - at) * MESH_FACE_VERTS, y0, y1,
                                  true);
        if (n < 0)
            break;
        count[b - rows[0] / MESH_BAND_ROWS] = n / MESH_FACE_VERTS;
        at += n / MESH_FACE_VERTS;
    }
    if (at != all || mesh_pack(v, all * MESH_FACE_VERTS, ox, oz, *out) < 0) {
        free(v);
        free(*out);
        *out = NULL;
        return MESHES_BROKEN; /* count and build disagree, or it does not pack: whole instead */
    }
    free(v);
    *faces = all;
    return MESHES_BUILT;
}

int mesh_bands_joined(const int old_band[MESH_BANDS + 1], const int rows[2], const int count[MESH_BANDS])
{
    int b0 = rows[0] / MESH_BAND_ROWS, b1 = rows[1] / MESH_BAND_ROWS, b, n;

    n = old_band[b0] + old_band[MESH_BANDS] - old_band[b1];
    for (b = b0; b < b1; b++)
        n += count[b - b0];
    return n;
}

void mesh_bands_join(const PackedVertex *old, const int old_band[MESH_BANDS + 1], const int rows[2],
                     const PackedVertex *mid, const int count[MESH_BANDS], PackedVertex *out,
                     int new_band[MESH_BANDS + 1])
{
    int b0 = rows[0] / MESH_BAND_ROWS, b1 = rows[1] / MESH_BAND_ROWS, b, m = 0;

    for (b = 0; b <= b0; b++)
        new_band[b] = old_band[b];
    for (b = b0; b < b1; b++) {
        new_band[b + 1] = new_band[b] + count[b - b0];
        m += count[b - b0];
    }
    for (b = b1 + 1; b <= MESH_BANDS; b++)
        new_band[b] = new_band[b1] + old_band[b] - old_band[b1];
    memcpy(out, old, (size_t)old_band[b0] * MESH_QUAD_VERTS * sizeof *out);
    memcpy(out + (size_t)old_band[b0] * MESH_QUAD_VERTS, mid, (size_t)m * MESH_QUAD_VERTS * sizeof *out);
    memcpy(out + (size_t)new_band[b1] * MESH_QUAD_VERTS, old + (size_t)old_band[b1] * MESH_QUAD_VERTS,
           (size_t)(old_band[MESH_BANDS] - old_band[b1]) * MESH_QUAD_VERTS * sizeof *out);
}
