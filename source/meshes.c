#include <3ds.h>
#include <string.h>

#include "chunk_mesh.h"
#include "gen_core.h"
#include "gpu_pipe.h"
#include "light.h"
#include "light_sky.h"
#include "mesh.h"
#include "mesh_pack.h"
#include "mesh_pool.h"
#include "meshes.h"
#include "meshes_build.h"
#include "meshes_job.h"
#include "sapling.h"
#include "stream.h"
#include "water_mesh.h"

/* The world's chunk meshes (meshes.h), moved out of main.c. */

/* One mesh per world slot, for the chunk in that slot (world.h);
 * s_meshed[j][i] says slot [j][i]'s chunk has its mesh built, which can be
 * empty (s_mesh NULL). oom- (12-01): packed (mesh_pack.h) when s_packed,
 * else MeshVertex (a mesh that would not pack); s_verts vertices. */
static void *s_mesh[WORLD_SLOTS][WORLD_SLOTS];
static int s_verts[WORLD_SLOTS][WORLD_SLOTS];
static bool s_packed[WORLD_SLOTS][WORLD_SLOTS];
static bool s_meshed[WORLD_SLOTS][WORLD_SLOTS];
static int s_band[WORLD_SLOTS][WORLD_SLOTS][MESH_BANDS + 1]; /* OPT-4: s_mesh's (mesh_bands.h) */
/* oom-: built (s_meshed) without a mesh, as there was no room for it
 * (mesh_pool.h); tried again once the player's chunk or the view changes. */
static bool s_missing[WORLD_SLOTS][WORLD_SLOTS];
/* Row 4-01: each chunk's water (water_mesh.h), built and freed with its
 * mesh; NULL when it has none. OPT-12: packed (mesh_pack.h). */
static PackedVertex *s_water[WORLD_SLOTS][WORLD_SLOTS];
static int s_water_verts[WORLD_SLOTS][WORLD_SLOTS];
/* Overnight 11-30: water: the chunk (cx, cz) each slot's water is from,
 * for drawing the farthest first; oom-: and its blocks' mesh, for where to
 * draw it and which to free first for room. */
static int s_water_at[WORLD_SLOTS][WORLD_SLOTS][2];
/* oom-: the player's chunk and the view at the last meshes_stream(). */
static int s_pcx, s_pcz, s_view;
/* w->torch_edits when meshes.c last relit round a change (row 3-03): a
 * change to a torch is told by it moving on. */
static unsigned s_torch_edits;

static void free_verts(void *vp, int *n)
{
    void **v = vp;

    if (*v) {
        gpu_free_later(*v); /* OPT-3: once no frame the GPU may draw reads it */
        *v = NULL;
    }
    *n = 0;
}

static void free_mesh(int i, int j)
{
    free_verts(&s_mesh[j][i], &s_verts[j][i]);
    free_verts(&s_water[j][i], &s_water_verts[j][i]);
    s_meshed[j][i] = false;
    s_missing[j][i] = false;
    s_packed[j][i] = false;
    meshes_job_freed(i, j); /* fps- */
}

void meshes_free(void)
{
    int i, j;

    for (j = 0; j < WORLD_SLOTS; j++)
        for (i = 0; i < WORLD_SLOTS; i++)
            free_mesh(i, j);
    meshes_job_edits_clear();
    gen_core_drain(); /* core-: this world is going, or its dimension changed */
}

/* oom-: linear memory for the meshes through mesh_pool.h. */
static void *pool_alloc(void *ctx, size_t bytes)
{
    (void)ctx;
    return linearAlloc(bytes);
}

static size_t pool_space(void *ctx)
{
    (void)ctx;
    return linearSpaceFree();
}

static bool pool_holds(void *ctx, int i, int j, int *cx, int *cz)
{
    (void)ctx;
    *cx = s_water_at[j][i][0];
    *cz = s_water_at[j][i][1];
    return s_mesh[j][i] || s_water[j][i];
}

static void pool_evict(void *ctx, int i, int j)
{
    (void)ctx;
    gpu_sync(); /* OPT-3: freed at once, even when the room is only in pieces */
    free_mesh(i, j); /* rebuilt by meshes_stream() when its turn comes */
}

static const MeshPoolOps s_pool = { NULL, pool_alloc, pool_space, pool_holds, pool_evict };

static void *room(size_t bytes, int cx, int cz)
{
    if (linearSpaceFree() < bytes + MESH_POOL_RESERVE)
        gpu_sync(); /* OPT-3: what the GPU no longer reads, freed first */
    return mesh_pool_alloc(&s_pool, bytes, s_pcx, s_pcz, cx, cz);
}

/* oom-: what a build came to: true unless built wrong; with no room, the
 * slot is left meshed with no mesh, so it is not tried every frame. */
static bool settle(int i, int j, int r)
{
    if (r == MESHES_BUILT)
        return true;
    free_mesh(i, j);
    s_meshed[j][i] = s_missing[j][i] = r == MESHES_NO_ROOM;
    return r == MESHES_NO_ROOM;
}

/* fps- (12-01): the slots for meshes_job.c (meshes_job.h). With no room,
 * a job's slot's old meshes go first, as when a chunk was freed, then built. */
void *meshes_job_room(size_t bytes, int cx, int cz)
{
    int i = world_slot(cx), j = world_slot(cz);
    void *p = room(bytes, cx, cz);

    if (p || !(s_mesh[j][i] || s_water[j][i]))
        return p;
    gpu_sync(); /* OPT-3: freed at once */
    free_verts(&s_mesh[j][i], &s_verts[j][i]);
    free_verts(&s_water[j][i], &s_water_verts[j][i]);
    s_packed[j][i] = false;
    return room(bytes, cx, cz);
}

void meshes_job_meshed(int cx, int cz, bool meshed)
{
    int i = world_slot(cx), j = world_slot(cz);

    s_meshed[j][i] = meshed;
    if (meshed) {
        s_missing[j][i] = false;
        s_water_at[j][i][0] = cx; /* overnight 11-30: water */
        s_water_at[j][i][1] = cz;
    }
}

bool meshes_job_stale(int cx, int cz)
{
    return !s_meshed[world_slot(cz)][world_slot(cx)];
}

void meshes_job_free(int cx, int cz)
{
    free_mesh(world_slot(cx), world_slot(cz));
}

/* A job's meshes, its blocks' and its water's, in place of the slot's old
 * ones, which go through gpu_free_later() (OPT-3: freed once no frame the
 * GPU may draw reads them). False only if built wrong (oom-: no room
 * leaves it undrawn). */
bool meshes_job_put(const MeshJob *jb)
{
    int i = world_slot(jb->cx), j = world_slot(jb->cz);

    if (jb->result == MESHES_BUILT) {
        free_verts(&s_mesh[j][i], &s_verts[j][i]);
        free_verts(&s_water[j][i], &s_water_verts[j][i]);
        s_mesh[j][i] = jb->mesh;
        s_verts[j][i] = jb->verts;
        s_packed[j][i] = jb->packed;
        s_water[j][i] = jb->water;
        s_water_verts[j][i] = jb->water_verts;
        memcpy(s_band[j][i], jb->band, sizeof jb->band);
    }
    return settle(i, j, jb->result);
}

bool meshes_stream(World *w, int pcx, int pcz, int view, int jobs)
{
    int i, j;

    if (w->map) /* row 7-04: the map drops the farthest chunk first */
        mapstore_center(w->map, pcx, pcz);
    if (pcx != s_pcx || pcz != s_pcz || view != s_view) /* oom-: room may be found now */
        for (j = 0; j < WORLD_SLOTS; j++)
            for (i = 0; i < WORLD_SLOTS; i++)
                if (s_missing[j][i])
                    s_meshed[j][i] = s_missing[j][i] = false;
    s_pcx = pcx;
    s_pcz = pcz;
    s_view = view;
    stream_put_away(w, pcx, pcz, view);
    for (j = 0; j < WORLD_SLOTS; j++)
        for (i = 0; i < WORLD_SLOTS; i++)
            if ((s_meshed[j][i] || s_mesh[j][i] || s_water[j][i]) &&
                !stream_keep_mesh(w, i, j, pcx, pcz, view))
                free_mesh(i, j); /* a stale mesh too (meshes_rebuild_around()) */
    if (!meshes_job_waiting(w, jobs == MESHES_FRAME)) /* opt-mesh: edits' other chunks */
        return false;
    return meshes_job_work(w, s_meshed, pcx, pcz, view, jobs); /* fps- */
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
    int touched[WORLD_TOUCHED_MAX][2], now[WORLD_TOUCHED_MAX][2], box[4];
    int n, m, k;
    bool torch = w->torch_edits != s_torch_edits;

    s_torch_edits = w->torch_edits;
    n = world_touched_chunks(w, x, z, touched);
    m = meshes_job_edit(touched, n, now); /* opt-mesh: its own now, the rest a frame each */
    for (k = 0; k < m; k++)
        if (s_meshed[world_slot(now[k][1])][world_slot(now[k][0])] &&
            !meshes_job_edited(w, now[k][0], now[k][1])) /* OPT-4: whole, or a part */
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
                if (!meshes_job_now(w, cx, cz))
                    return false;
            } else {
                s_meshed[j][i] = false; /* stale for torch light: kept, drawn */
            }
        }
    return true;
}

/* Rebuild only the water mesh of loaded chunk (cx, cz), whose blocks' mesh
 * a change of water does not touch (the blocks' mesh treats water as air).
 * False only if built wrong. */
static bool build_water(const World *w, int cx, int cz)
{
    int i = world_slot(cx), j = world_slot(cz);
    const Chunk *nb[NB_COUNT];

    free_verts(&s_water[j][i], &s_water_verts[j][i]);
    world_neighbours(w, cx, cz, nb);
    s_water_at[j][i][0] = cx; /* overnight 11-30: water */
    s_water_at[j][i][1] = cz;
    return settle(i, j, meshes_build_packed(&s_water[j][i], &s_water_verts[j][i],
                                            world_chunk(w, cx, cz), nb, cx, cz, water_mesh_count,
                                            water_mesh_packed, room));
}

/* What meshes_water_changed() redoes in each slot's chunk: REDO_WATER its
 * water mesh, REDO_ALL both (a torch went in it or beside it, or a plant
 * was washed away: row 4-03). */
enum { REDO_NONE, REDO_WATER, REDO_ALL };

bool meshes_water_changed(const World *w, const WaterFlowChange *ch, int n)
{
    static uint8_t redo[WORLD_SLOTS][WORLD_SLOTS];
    int touched[WORLD_TOUCHED_MAX][2], box[4];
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
        if (ch[k].sky && light_sky_touched_box(w, ch[k].x, ch[k].y, ch[k].z, box)) /* BUILD-5: a moved block's sky light */
            for (cz = box[1]; cz <= box[3]; cz++)
                for (cx = box[0]; cx <= box[2]; cx++)
                    if (world_chunk(w, cx, cz) && redo[world_slot(cz)][world_slot(cx)] != REDO_ALL)
                        s_meshed[world_slot(cz)][world_slot(cx)] = false;
    }
    s_torch_edits = w->torch_edits;
    for (j = 0; j < WORLD_SLOTS; j++)
        for (i = 0; i < WORLD_SLOTS; i++) {
            const WorldSlot *sl = &w->slots[j][i];

            if (redo[j][i] == REDO_NONE || !sl->loaded)
                continue;
            if (!s_meshed[j][i] && redo[j][i] == REDO_WATER)
                continue; /* stale now: rebuilt whole soon */
            if (!(redo[j][i] == REDO_ALL ? meshes_job_now(w, sl->cx, sl->cz)
                                         : build_water(w, sl->cx, sl->cz)))
                return false;
        }
    return true;
}

bool meshes_busy(const World *w)
{
    StreamJob jb;

    return stream_next(w, s_meshed, s_pcx, s_pcz, s_view, &jb);
}

int meshes_held(void)
{
    int i, j, n = 0;

    for (j = 0; j < WORLD_SLOTS; j++)
        for (i = 0; i < WORLD_SLOTS; i++)
            n += s_mesh[j][i] != NULL || s_water[j][i] != NULL;
    return n;
}

void meshes_slot(int i, int j, MeshesSlot *out)
{
    out->mesh = s_mesh[j][i];
    out->verts = s_verts[j][i];
    out->packed = s_packed[j][i];
    out->water = s_water[j][i];
    out->water_verts = s_water_verts[j][i];
    out->cx = s_water_at[j][i][0];
    out->cz = s_water_at[j][i][1];
    out->band = s_band[j][i];
}
