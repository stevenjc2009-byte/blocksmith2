#include <3ds.h>

#include "gpu.h"
#include "mesh_pack.h"
#include "meshes.h"
#include "view_cull.h"
#include "water_look.h"

/* Drawing the world's chunk meshes (meshes.h), moved out of meshes.c
 * (OPT-1, 12-02, 400-line rule): only the chunks the camera can see
 * (view_cull.h). */

/* The slots with something to draw (water: their water) whose chunk mvp
 * may show: slot[k] = j * WORLD_SLOTS + i, k < the count returned; *had:
 * how many had something, seen or not. */
static int seen_slots(const Mat4 *mvp, bool water, int slot[], int *had)
{
    static int at[VIEW_CULL_MAX][2], all[VIEW_CULL_MAX], seen[VIEW_CULL_MAX];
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
    m = view_cull_seen(mvp, (const int (*)[2])at, n, seen);
    for (k = 0; k < m; k++)
        slot[k] = all[seen[k]];
    return m;
}

void meshes_draw(const Mat4 *mvp)
{
    static int slot[VIEW_CULL_MAX];
    MeshesSlot s;
    int k, had, n = seen_slots(mvp, false, slot, &had);

    for (k = 0; k < n; k++) {
        meshes_slot(slot[k] % WORLD_SLOTS, slot[k] / WORLD_SLOTS, &s);
        if (s.packed)
            gpu_draw_packed(s.mesh, s.verts / MESH_QUAD_VERTS, (float)(s.cx * CHUNK_SIZE),
                            (float)(s.cz * CHUNK_SIZE), mvp);
        else
            gpu_draw(s.mesh, s.verts, mvp);
    }
}

void meshes_draw_water(const Mat4 *mvp, float ex, float ez)
{
    /* Overnight 11-30: water: the chunks' water farthest first, so nearer
     * water is mixed over farther, and its tiles moving. */
    static float x[VIEW_CULL_MAX], z[VIEW_CULL_MAX];
    static int slot[VIEW_CULL_MAX], order[VIEW_CULL_MAX];
    MeshesSlot s;
    int k, had, n = seen_slots(mvp, true, slot, &had);

    if (had == 0)
        return;
    gpu_water_animate(osGetTime()); /* as before OPT-1: whenever any chunk has water */
    if (n == 0)
        return;
    for (k = 0; k < n; k++) {
        meshes_slot(slot[k] % WORLD_SLOTS, slot[k] / WORLD_SLOTS, &s);
        x[k] = ((float)s.cx + 0.5f) * (float)CHUNK_SIZE;
        z[k] = ((float)s.cz + 0.5f) * (float)CHUNK_SIZE;
    }
    water_order_far_first(x, z, n, ex, ez, order);
    gpu_see_through(true);
    for (k = 0; k < n; k++) {
        meshes_slot(slot[order[k]] % WORLD_SLOTS, slot[order[k]] / WORLD_SLOTS, &s);
        gpu_draw(s.water, s.water_verts, mvp);
    }
    gpu_see_through(false);
}
