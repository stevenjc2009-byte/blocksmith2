#include <3ds.h>
#include <string.h>

#include "chunk_mesh.h"
#include "gpu.h"
#include "light.h"
#include "light_sky.h"
#include "mesh.h"
#include "meshes.h"
#include "sapling.h"
#include "stream.h"
#include "water_look.h"
#include "water_mesh.h"

/* The world's chunk meshes (meshes.h), moved out of main.c. */

/* One mesh per world slot, for the chunk in that slot (world.h);
 * s_meshed[j][i] says slot [j][i]'s chunk has its mesh built, which can be
 * empty (s_mesh NULL). */
static MeshVertex *s_mesh[WORLD_SLOTS][WORLD_SLOTS];
static int s_verts[WORLD_SLOTS][WORLD_SLOTS];
static bool s_meshed[WORLD_SLOTS][WORLD_SLOTS];
/* Row 4-01: each chunk's water (water_mesh.h), built and freed with its
 * mesh; NULL when it has none. */
static MeshVertex *s_water[WORLD_SLOTS][WORLD_SLOTS];
static int s_water_verts[WORLD_SLOTS][WORLD_SLOTS];
/* Overnight 11-30: water: the chunk (cx, cz) each slot's water is from,
 * for drawing the farthest first. */
static int s_water_at[WORLD_SLOTS][WORLD_SLOTS][2];
/* w->torch_edits when meshes.c last relit round a change (row 3-03): a
 * change to a torch is told by it moving on. */
static unsigned s_torch_edits;

static void free_verts(MeshVertex **v, int *n)
{
    if (*v) {
        linearFree(*v);
        *v = NULL;
    }
    *n = 0;
}

static void free_mesh(int i, int j)
{
    free_verts(&s_mesh[j][i], &s_verts[j][i]);
    free_verts(&s_water[j][i], &s_water_verts[j][i]);
    s_meshed[j][i] = false;
}

void meshes_free(void)
{
    int i, j;

    for (j = 0; j < WORLD_SLOTS; j++)
        for (i = 0; i < WORLD_SLOTS; i++)
            free_mesh(i, j);
}

typedef int (*CountFn)(const Chunk *c, const Chunk *const nb[NB_COUNT]);
typedef int (*BuildFn)(const Chunk *c, const Chunk *const nb[NB_COUNT], float ox, float oz,
                       MeshVertex *out, int max_verts);

/* Count and build one of chunk (cx, cz)'s meshes into *v (left NULL when
 * it has no faces), *n vertices. False if out of memory. */
static bool build_verts(MeshVertex **v, int *n, const Chunk *c, const Chunk *const nb[NB_COUNT],
                        int cx, int cz, CountFn count, BuildFn build)
{
    int faces = count(c, nb);

    if (faces == 0)
        return true;
    *v = linearAlloc(faces * MESH_FACE_VERTS * sizeof(MeshVertex));
    if (!*v)
        return false;
    *n = build(c, nb, (float)(cx * CHUNK_SIZE), (float)(cz * CHUNK_SIZE), *v,
               faces * MESH_FACE_VERTS);
    if (*n <= 0)
        return false;
    GSPGPU_FlushDataCache(*v, *n * sizeof(MeshVertex));
    return true;
}

/* (Re)build the meshes of loaded chunk (cx, cz), its blocks' and its
 * water's, in linear memory for the GPU. Only between frames:
 * gpu_frame_end() has waited for the GPU, so the old meshes are no longer
 * being read. False if out of memory. */
static bool build_mesh(const World *w, int cx, int cz)
{
    int i = world_slot(cx), j = world_slot(cz);
    const Chunk *c = world_chunk(w, cx, cz);
    const Chunk *nb[NB_COUNT];

    free_mesh(i, j);
    if (c == NULL)
        return true;
    world_neighbours(w, cx, cz, nb);
    s_meshed[j][i] = true;
    s_water_at[j][i][0] = cx; /* overnight 11-30: water */
    s_water_at[j][i][1] = cz;
    /* fxp- (12-01): the water reuses the light the blocks' mesh works out
     * here, and no older light: forgotten first, as the blocks' mesh may
     * have no faces and build none. */
    light_forget();
    light_sky_forget();
    if (!build_verts(&s_mesh[j][i], &s_verts[j][i], c, nb, cx, cz, chunk_mesh_count,
                     chunk_mesh_build) ||
        !build_verts(&s_water[j][i], &s_water_verts[j][i], c, nb, cx, cz, water_mesh_count,
                     water_mesh_build_after)) {
        free_mesh(i, j);
        return false;
    }
    return true;
}

bool meshes_stream(World *w, int pcx, int pcz, int view, int jobs)
{
    StreamJob job;
    int i, j;

    if (w->map) /* row 7-04: the map drops the farthest chunk first */
        mapstore_center(w->map, pcx, pcz);
    stream_put_away(w, pcx, pcz, view);
    for (j = 0; j < WORLD_SLOTS; j++)
        for (i = 0; i < WORLD_SLOTS; i++)
            if ((s_meshed[j][i] || s_mesh[j][i] || s_water[j][i]) &&
                !stream_keep_mesh(w, i, j, pcx, pcz, view))
                free_mesh(i, j); /* a stale mesh too (meshes_rebuild_around()) */
    while ((jobs == MESHES_ALL || jobs-- > 0) &&
           stream_next(w, s_meshed, pcx, pcz, view, &job)) {
        if (job.kind == STREAM_LOAD) {
            free_mesh(world_slot(job.cx), world_slot(job.cz));
            world_load(w, job.cx, job.cz);
        } else if (!build_mesh(w, job.cx, job.cz)) {
            return false;
        }
    }
    return true;
}

/* Is chunk (cx, cz) one of the n in touched? */
static bool in_list(const int touched[WORLD_TOUCHED_MAX][2], int n, int cx, int cz)
{
    int k;

    for (k = 0; k < n; k++)
        if (touched[k][0] == cx && touched[k][1] == cz)
            return true;
    return false;
}

/* Mark box's loaded chunks not in touched (n of them) stale: kept, drawn,
 * rebuilt by meshes_stream(). */
static void stale_box(const World *w, const int box[4], const int touched[WORLD_TOUCHED_MAX][2], int n)
{
    int cx, cz;

    for (cz = box[1]; cz <= box[3]; cz++)
        for (cx = box[0]; cx <= box[2]; cx++)
            if (world_chunk(w, cx, cz) && !in_list(touched, n, cx, cz))
                s_meshed[world_slot(cz)][world_slot(cx)] = false;
}

/* The same for the chunks light_touched_mask() set round block (x, z):
 * the torch light's box less its far corners (fxp- 12-01). */
static void stale_mask(const World *w, int x, int z, uint32_t mask,
                       const int touched[WORLD_TOUCHED_MAX][2], int n)
{
    int dx, dz, cx, cz;

    for (dz = 0; dz < LIGHT_TOUCH_SIDE; dz++)
        for (dx = 0; dx < LIGHT_TOUCH_SIDE; dx++) {
            if (!(mask >> (dz * LIGHT_TOUCH_SIDE + dx) & 1u))
                continue;
            cx = block_to_chunk(x) + dx - 2;
            cz = block_to_chunk(z) + dz - 2;
            if (world_chunk(w, cx, cz) && !in_list(touched, n, cx, cz))
                s_meshed[world_slot(cz)][world_slot(cx)] = false;
        }
}

bool meshes_rebuild_around(const World *w, int x, int y, int z)
{
    int touched[WORLD_TOUCHED_MAX][2], box[4];
    int n, k;
    bool torch = w->torch_edits != s_torch_edits;

    s_torch_edits = w->torch_edits;
    n = world_touched_chunks(w, x, z, touched);
    for (k = 0; k < n; k++)
        if (s_meshed[world_slot(touched[k][1])][world_slot(touched[k][0])] &&
            !build_mesh(w, touched[k][0], touched[k][1]))
            return false;
    stale_mask(w, x, z, light_touched_mask(w, x, y, z, torch), touched, n);
    if (light_sky_touched_box(w, x, y, z, box)) /* sky light, which caves (cav-) carry far */
        stale_box(w, box, touched, n);
    return true;
}

bool meshes_rebuild_grown(const World *w, const int at[3])
{
    int near[4], far[4], cx, cz;

    if (!sapling_tree_box(w, at[0], at[1], at[2], 0, near))
        return meshes_rebuild_around(w, at[0], at[1], at[2]);
    sapling_tree_box(w, at[0], at[1], at[2], LIGHT_REACH, far);
    for (cz = far[1]; cz <= far[3]; cz++)
        for (cx = far[0]; cx <= far[2]; cx++) {
            int i = world_slot(cx), j = world_slot(cz);

            if (!world_chunk(w, cx, cz) || !s_meshed[j][i])
                continue;
            if (cx >= near[0] && cx <= near[2] && cz >= near[1] && cz <= near[3]) {
                if (!build_mesh(w, cx, cz))
                    return false;
            } else {
                s_meshed[j][i] = false; /* stale for torch light: kept, drawn */
            }
        }
    return true;
}

/* Rebuild only the water mesh of loaded chunk (cx, cz), whose blocks' mesh
 * a change of water does not touch (the blocks' mesh treats water as air).
 * False if out of memory. */
static bool build_water(const World *w, int cx, int cz)
{
    int i = world_slot(cx), j = world_slot(cz);
    const Chunk *nb[NB_COUNT];

    free_verts(&s_water[j][i], &s_water_verts[j][i]);
    world_neighbours(w, cx, cz, nb);
    s_water_at[j][i][0] = cx; /* overnight 11-30: water */
    s_water_at[j][i][1] = cz;
    if (!build_verts(&s_water[j][i], &s_water_verts[j][i], world_chunk(w, cx, cz), nb, cx, cz,
                     water_mesh_count, water_mesh_build)) {
        free_mesh(i, j);
        return false;
    }
    return true;
}

/* What meshes_water_changed() redoes in each slot's chunk: REDO_WATER its
 * water mesh, REDO_ALL both (a torch went in it or beside it, or a plant
 * was washed away: row 4-03). */
enum { REDO_NONE, REDO_WATER, REDO_ALL };

bool meshes_water_changed(const World *w, const WaterFlowChange *ch, int n)
{
    static uint8_t redo[WORLD_SLOTS][WORLD_SLOTS];
    int touched[WORLD_TOUCHED_MAX][2];
    int k, t, m, i, j, cx, cz;

    if (n == 0)
        return true;
    memset(redo, REDO_NONE, sizeof redo);
    /* Each built mesh a change shows in, once however many changes it has;
     * a chunk still waiting for its mesh gets them when it is built. */
    for (k = 0; k < n; k++) {
        m = world_touched_chunks(w, ch[k].x, ch[k].z, touched);
        for (t = 0; t < m; t++) {
            uint8_t *r = &redo[world_slot(touched[t][1])][world_slot(touched[t][0])];
            int want = ch[k].torch || ch[k].plant ? REDO_ALL : REDO_WATER;

            if (s_meshed[world_slot(touched[t][1])][world_slot(touched[t][0])] && *r < want)
                *r = (uint8_t)want;
        }
    }
    /* A torch washed away: the chunks round it it lit go stale, as when one
     * is broken (meshes_rebuild_around()). Water lets light through like
     * air, so no other change of water changes any light. */
    for (k = 0; k < n; k++) {
        uint32_t mask = ch[k].torch ? light_touched_mask(w, ch[k].x, ch[k].y, ch[k].z, true) : 0;

        for (t = 0; t < LIGHT_TOUCH_SIDE * LIGHT_TOUCH_SIDE; t++) /* fxp- 12-01: its far corners left */
            if (mask >> t & 1u) {
                cx = block_to_chunk(ch[k].x) + t % LIGHT_TOUCH_SIDE - 2;
                cz = block_to_chunk(ch[k].z) + t / LIGHT_TOUCH_SIDE - 2;
                if (world_chunk(w, cx, cz) && redo[world_slot(cz)][world_slot(cx)] != REDO_ALL)
                    s_meshed[world_slot(cz)][world_slot(cx)] = false; /* stale: kept, drawn */
            }
    }
    s_torch_edits = w->torch_edits;
    for (j = 0; j < WORLD_SLOTS; j++)
        for (i = 0; i < WORLD_SLOTS; i++) {
            const WorldSlot *sl = &w->slots[j][i];

            if (redo[j][i] == REDO_NONE || !sl->loaded)
                continue;
            if (!s_meshed[j][i] && redo[j][i] == REDO_WATER)
                continue; /* stale now: rebuilt whole soon */
            if (!(redo[j][i] == REDO_ALL ? build_mesh(w, sl->cx, sl->cz)
                                         : build_water(w, sl->cx, sl->cz)))
                return false;
        }
    return true;
}

void meshes_draw(const Mat4 *mvp)
{
    int i, j;

    for (j = 0; j < WORLD_SLOTS; j++)
        for (i = 0; i < WORLD_SLOTS; i++)
            gpu_draw(s_mesh[j][i], s_verts[j][i], mvp);
}

void meshes_draw_water(const Mat4 *mvp, float ex, float ez)
{
    /* Overnight 11-30: water: the chunks' water farthest first, so nearer
     * water is mixed over farther, and its tiles moving. */
    static float x[WORLD_SLOTS * WORLD_SLOTS], z[WORLD_SLOTS * WORLD_SLOTS];
    static int slot[WORLD_SLOTS * WORLD_SLOTS], order[WORLD_SLOTS * WORLD_SLOTS];
    int i, j, k, n = 0;

    for (j = 0; j < WORLD_SLOTS; j++)
        for (i = 0; i < WORLD_SLOTS; i++)
            if (s_water_verts[j][i] > 0) {
                x[n] = ((float)s_water_at[j][i][0] + 0.5f) * (float)CHUNK_SIZE;
                z[n] = ((float)s_water_at[j][i][1] + 0.5f) * (float)CHUNK_SIZE;
                slot[n++] = j * WORLD_SLOTS + i;
            }
    if (n == 0)
        return;
    gpu_water_animate(osGetTime());
    water_order_far_first(x, z, n, ex, ez, order);
    gpu_see_through(true);
    for (k = 0; k < n; k++) {
        j = slot[order[k]] / WORLD_SLOTS;
        i = slot[order[k]] % WORLD_SLOTS;
        gpu_draw(s_water[j][i], s_water_verts[j][i], mvp);
    }
    gpu_see_through(false);
}
