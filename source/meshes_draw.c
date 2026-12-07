#include <3ds.h>

#include "gpu.h"
#include "mesh_bands.h"
#include "mesh_pack.h"
#include "meshes.h"
#include "view_cull.h"

/* Drawing the world's chunk meshes (meshes.h), moved out of meshes.c
 * (OPT-1, 12-02, 400-line rule): only the chunks the camera can see
 * (view_cull.h); OPT-20: the solid ones nearest first, the water farthest
 * first. */

/* The slots with something to draw (water: their water) whose chunk mvp
 * may show, in draw order (nearest to the eye at (ex, ez) first, or
 * farthest first): slot[k] = j * WORLD_SLOTS + i, k < the count returned;
 * *had: how many had something, seen or not. */
static int seen_slots(const Mat4 *mvp, bool water, float ex, float ez, int slot[], int *had)
{
    static int at[VIEW_CULL_MAX][2], all[VIEW_CULL_MAX], order[VIEW_CULL_MAX];
    MeshesSlot s;
    int i, j, k, n = 0, m;

    for (j = 0; j < WORLD_SLOTS; j++)
        for (i = 0; i < WORLD_SLOTS; i++) {
            meshes_slot(i, j, &s);
            if (water ? s.water_verts <= 0 : !s.mesh || s.verts <= 0)
                continue;
            at[n][0] = s.cx;
            at[n][1] = s.cz;
            all[n++] = j * WORLD_SLOTS + i;
        }
    *had = n;
    m = view_cull_order(mvp, (const int (*)[2])at, n, ex, ez, water, order);
    for (k = 0; k < m; k++)
        slot[k] = all[order[k]];
    return m;
}

static int s_drawn;

int meshes_drawn(void)
{
    return s_drawn;
}

void meshes_draw(const Mat4 *mvp, float ex, float ez)
{
    static int slot[VIEW_CULL_MAX];
    MeshesSlot s;
    int k, had, first, faces, n = seen_slots(mvp, false, ex, ez, slot, &had);

    s_drawn = 0;
    for (k = 0; k < n; k++) {
        meshes_slot(slot[k] % WORLD_SLOTS, slot[k] / WORLD_SLOTS, &s);
        if (!s.packed) {
            gpu_draw(s.mesh, s.verts, mvp); /* rare (mesh_job.h): whole */
            s_drawn++;
        } else if (mesh_bands_run(s.band, mvp, s.cx, s.cz, &first, &faces)) {
            /* OPT-4: only the run of bands mvp may show (mesh_bands.h) */
            gpu_draw_packed((const PackedVertex *)s.mesh + (size_t)first * MESH_QUAD_VERTS, faces,
                            (float)(s.cx * CHUNK_SIZE), (float)(s.cz * CHUNK_SIZE), mvp);
            s_drawn++;
        }
    }
}

void meshes_draw_water(const Mat4 *mvp, float ex, float ez)
{
    /* Overnight 11-30: water: the chunks' water farthest first, so nearer
     * water is mixed over farther, and its tiles moving. */
    static int slot[VIEW_CULL_MAX];
    MeshesSlot s;
    int k, had, n = seen_slots(mvp, true, ex, ez, slot, &had);

    if (had == 0)
        return;
    gpu_water_animate(osGetTime()); /* as before OPT-1: whenever any chunk has water */
    if (n == 0)
        return;
    gpu_see_through(true);
    for (k = 0; k < n; k++) {
        meshes_slot(slot[k] % WORLD_SLOTS, slot[k] / WORLD_SLOTS, &s);
        gpu_draw_packed(s.water, s.water_verts / MESH_QUAD_VERTS, (float)(s.cx * CHUNK_SIZE),
                        (float)(s.cz * CHUNK_SIZE), mvp); /* OPT-12 */
    }
    gpu_see_through(false);
}
