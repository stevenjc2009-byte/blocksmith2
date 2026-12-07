#include <3ds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gen_core.h"
#include "gen_job.h"
#include "mesh_edits.h"
#include "meshes.h"
#include "meshes_build.h"
#include "meshes_job.h"
#include "stream_gen.h"
#include "water_mesh.h"

/* fps- (12-01): meshes.c's mesh jobs (meshes_job.h). A chunk built whole
 * took 56 ms on an Old 3DS (88 at most), in frames of 33. */

/* The stream's job, and the stream's time a frame for its pieces: 7 ms of
 * the 33 at 30 fps (the rest of a frame took 10, 22 at most; a piece takes
 * up to 13 more). Measured in Azahar: 10 ms left 8 frames late in a walk,
 * 7 left 2 (one a chunk made, 66 ms) with new chunks in 1 s on average. */
static MeshJob s_job;
static bool s_whole; /* each mesh whole: meshes_stream() with jobs */
#define FRAME_TICKS ((uint64_t)SYSCLOCK_ARM11 / 1000u * 7u)
/* opt-mesh (12-02): the chunks edits touched past their own, rebuilt one a
 * frame by meshes_job_waiting() (mesh_edits.h). */
static MeshEdits s_edits;
static MeshEdits s_before; /* OPT-4: s_edits before the last meshes_job_edit() */
static bool s_cell;        /* OPT-4: in meshes_rebuild_cell(), its rows in s_rows */
static int s_rows[2];

static void *job_room(void *ctx, size_t bytes, int cx, int cz)
{
    (void)ctx;
    return meshes_job_room(bytes, cx, cz);
}

static void job_release(void *ctx, void *p)
{
    (void)ctx;
    linearFree(p);
}

static void job_flush(void *ctx, const void *p, size_t bytes)
{
    (void)ctx;
    GSPGPU_FlushDataCache(p, bytes);
}

static const MeshJobOps s_ops = { job_room, job_release, job_flush, NULL };

#ifdef BS2_MESH_TIMES
/* opt-mesh (12-02): with EXTRA_DEFS=-DBS2_MESH_TIMES, the ms each stage of
 * a chunk's meshes took (mesh_job.h's MESH_JOB_*), on average over the
 * last 16 chunks built, to the debug log (svcOutputDebugString(): Azahar's
 * log, Debug.Emulated). A dropped job's pieces count, its chunk does not. */
#define TIMES_CHUNKS 16
static uint64_t s_ticks[MESH_JOB_WATER + 1];
static int s_chunks;

static void times_print(void)
{
    char line[160];
    double ms = 1000.0 / (double)SYSCLOCK_ARM11 / TIMES_CHUNKS;
    int n = snprintf(line, sizeof line,
                     "mesh ms a chunk (%d): light %.2f sky %.2f build %.2f pack %.2f water %.2f total %.2f",
                     TIMES_CHUNKS, s_ticks[0] * ms, s_ticks[1] * ms, s_ticks[2] * ms, s_ticks[3] * ms,
                     s_ticks[4] * ms, (s_ticks[0] + s_ticks[1] + s_ticks[2] + s_ticks[3] + s_ticks[4]) * ms);

    svcOutputDebugString(line, n);
    memset(s_ticks, 0, sizeof s_ticks);
    s_chunks = 0;
}

static bool step(MeshJob *jb)
{
    int stage = jb->stage;
    uint64_t t = svcGetSystemTick();
    bool last = mesh_job_step(jb, &s_ops);

    s_ticks[stage] += svcGetSystemTick() - t;
    if (last && ++s_chunks == TIMES_CHUNKS)
        times_print();
    return last;
}
#else
static bool step(MeshJob *jb)
{
    return mesh_job_step(jb, &s_ops);
}
#endif

/* Every piece left, at once (mesh_job_finish(), timed with the rest). */
static void finish(MeshJob *jb)
{
    while (jb->on && !step(jb))
        ;
}

/* Start a job on loaded chunk (cx, cz); its slot counts as meshed. */
static void begin(const World *w, MeshJob *jb, int cx, int cz)
{
    const Chunk *nb[NB_COUNT];

    world_neighbours(w, cx, cz, nb);
    mesh_job_start(jb, world_chunk(w, cx, cz), nb, cx, cz);
    meshes_job_meshed(cx, cz, true);
}

/* Drop the stream's job: built again later (its old meshes, if any, stay
 * drawn till then). */
static void drop(void)
{
    if (s_job.on)
        meshes_job_meshed(s_job.cx, s_job.cz, false);
    mesh_job_drop(&s_job, &s_ops);
}

void meshes_job_freed(int i, int j)
{
    if (s_job.on && world_slot(s_job.cx) == i && world_slot(s_job.cz) == j)
        drop();
}

bool meshes_job_now(const World *w, int cx, int cz)
{
    MeshJob jb;

    drop();
    if (world_chunk(w, cx, cz) == NULL) {
        meshes_job_free(cx, cz);
        return true;
    }
    begin(w, &jb, cx, cz);
    finish(&jb);
    return meshes_job_put(&jb);
}

/* The stream's work (stream_work.h); ctx is the world. */
static uint64_t work_now(void *ctx)
{
    (void)ctx;
    return svcGetSystemTick();
}

static bool work_busy(void *ctx)
{
    (void)ctx;
    return s_job.on;
}

static void work_load(void *ctx, int cx, int cz)
{
    meshes_job_free(cx, cz);
    world_load(ctx, cx, cz);
}

/* hitch- (12-01): a load's plans first, a piece at a time (gen_job.h). */
static bool work_prep(void *ctx, int cx, int cz)
{
    return gen_job_prep(((const World *)ctx)->seed, cx, cz);
}

static void work_begin(void *ctx, int cx, int cz)
{
    begin(ctx, &s_job, cx, cz);
}

/* The job's next piece, unless its chunks may have changed since it began:
 * stale, or a chunk loaded or put away (dropped, so begun again). */
static bool work_piece(void *ctx)
{
    const Chunk *nb[NB_COUNT];

    world_neighbours(ctx, s_job.cx, s_job.cz, nb);
    if (meshes_job_stale(s_job.cx, s_job.cz) || world_chunk(ctx, s_job.cx, s_job.cz) != s_job.c ||
        memcmp(nb, s_job.nb, sizeof nb) != 0) {
        drop();
        return true;
    }
    if (s_whole)
        finish(&s_job);
    else if (!step(&s_job))
        return true;
    return meshes_job_put(&s_job);
}

/* core-: the worker's chunk into the world. */
static void work_take(void *ctx, const GenWorkJob *j)
{
    meshes_job_free(j->cx, j->cz);
    gen_work_give(j, ctx);
}

static void work_kick(void *ctx)
{
    (void)ctx;
    gen_core_kick();
}

bool meshes_job_work(World *w, const bool meshed[WORLD_SLOTS][WORLD_SLOTS], int pcx, int pcz,
                     int view, int jobs)
{
    StreamWorkOps ops = { work_now, work_busy, work_load, work_begin, work_piece, NULL };
    StreamGenOps gops;
    GenWork *q;
    StreamBudget b;
    bool ok;

    ops.ctx = w;
    s_whole = jobs != MESHES_FRAME;
    stream_budget_start(&b, svcGetSystemTick(), s_whole ? 0 : FRAME_TICKS,
                        jobs == MESHES_ALL || !s_whole ? 0 : jobs);
    q = s_whole ? NULL : gen_core();
    if (q != NULL) { /* core-: a New 3DS's spare core makes the chunks */
        gops.ops = ops;
        gops.take = work_take;
        gops.kick = work_kick;
        ok = stream_gen(w, meshed, pcx, pcz, view, &b, &gops, q);
    } else /* hitch-: whole, a load plans as it goes */
        ok = stream_work_prep(w, meshed, pcx, pcz, view, &b, &ops, s_whole ? NULL : work_prep);
    if (!s_job.on) /* opt-mesh (OPT-17): the scratch list back to the heap after a while idle */
        mesh_job_idle();
    return ok;
}

int meshes_job_edit(const int touched[WORLD_TOUCHED_MAX][2], int n, int now[WORLD_TOUCHED_MAX][2])
{
    s_before = s_edits; /* OPT-4: meshes_job_part() */
    return mesh_edits_plan(&s_edits, touched, n, now);
}

void meshes_job_edits_clear(void)
{
    mesh_edits_clear(&s_edits);
}

bool meshes_job_waiting(const World *w, bool one)
{
    int at[2];

    while (mesh_edits_take(&s_edits, at)) {
        /* Still loaded and built: else the stream builds it anew anyway. */
        if (world_chunk(w, at[0], at[1]) && !meshes_job_stale(at[0], at[1]) &&
            !meshes_job_now(w, at[0], at[1]))
            return false;
        if (one)
            break;
    }
    return true;
}

/* OPT-4 (12-06): the part rebuild (meshes_job.h). */
static int s_parts;

int meshes_part_count(void)
{
    return s_parts;
}

static bool queued(const MeshEdits *q, int cx, int cz)
{
    int k;

    for (k = 0; k < q->n; k++)
        if (q->at[k][0] == cx && q->at[k][1] == cz)
            return true;
    return false;
}

bool meshes_job_part(const World *w, int cx, int cz, const int rows[2])
{
    const Chunk *nb[NB_COUNT];
    const Chunk *c = world_chunk(w, cx, cz);
    int i = world_slot(cx), j = world_slot(cz), count[MESH_BANDS], faces, all, r;
    PackedVertex *mid;
    MeshesSlot s;
    MeshJob jb;

    /* Whole when the old list is not this chunk's as it was a moment ago:
     * none, unpacked, the stream's job on it, or waiting to be rebuilt. */
    meshes_slot(i, j, &s);
    if (c == NULL || s.mesh == NULL || !s.packed || (s_job.on && s_job.cx == cx && s_job.cz == cz) ||
        queued(&s_before, cx, cz))
        return meshes_job_now(w, cx, cz);
    drop();
    world_neighbours(w, cx, cz, nb);
    r = mesh_bands_build(c, nb, cx, cz, rows, &mid, &faces, count);
    if (r != MESHES_BUILT)
        return meshes_job_now(w, cx, cz);
    memset(&jb, 0, sizeof jb);
    jb.cx = cx;
    jb.cz = cz;
    all = mesh_bands_joined(s.band, rows, count);
    jb.mesh = all > 0 ? meshes_job_room((size_t)all * MESH_QUAD_VERTS * sizeof(PackedVertex), cx, cz) : NULL;
    meshes_slot(i, j, &s); /* no room frees the slot's own lists first */
    if ((all > 0 && jb.mesh == NULL) || s.mesh == NULL) {
        if (jb.mesh)
            linearFree(jb.mesh);
        free(mid);
        return meshes_job_now(w, cx, cz);
    }
    if (all > 0) {
        mesh_bands_join(s.mesh, s.band, rows, mid, count, jb.mesh, jb.band);
        job_flush(NULL, jb.mesh, (size_t)all * MESH_QUAD_VERTS * sizeof(PackedVertex));
    }
    free(mid);
    /* The water's mesh whole: it has its own list (water_mesh.h). */
    r = meshes_build_packed(&jb.water, &jb.water_verts, c, nb, cx, cz, water_mesh_count, water_mesh_packed,
                            meshes_job_room);
    if (r != MESHES_BUILT) {
        if (jb.mesh)
            linearFree(jb.mesh);
        if (jb.water)
            linearFree(jb.water);
        return meshes_job_now(w, cx, cz);
    }
    jb.result = MESHES_BUILT;
    jb.packed = true;
    jb.verts = all * MESH_QUAD_VERTS;
    s_parts++;
    return meshes_job_put(&jb);
}

bool meshes_job_edited(const World *w, int cx, int cz)
{
    return s_cell ? meshes_job_part(w, cx, cz, s_rows) : meshes_job_now(w, cx, cz);
}

/* In meshes.h: meshes_rebuild_around(), the edit's chunks a part each. */
bool meshes_rebuild_cell(const World *w, int x, int y, int z)
{
    bool ok;

    mesh_bands_rows(w, x, y, z, s_rows);
    s_cell = true;
    ok = meshes_rebuild_around(w, x, y, z);
    s_cell = false;
    return ok;
}
