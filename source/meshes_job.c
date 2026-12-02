#include <3ds.h>
#include <string.h>

#include "gen_job.h"
#include "mesh_edits.h"
#include "meshes.h"
#include "meshes_job.h"
#include "stream_work.h"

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
    mesh_job_finish(&jb, &s_ops);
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
        mesh_job_finish(&s_job, &s_ops);
    else if (!mesh_job_step(&s_job, &s_ops))
        return true;
    return meshes_job_put(&s_job);
}

bool meshes_job_work(World *w, const bool meshed[WORLD_SLOTS][WORLD_SLOTS], int pcx, int pcz,
                     int view, int jobs)
{
    StreamWorkOps ops = { work_now, work_busy, work_load, work_begin, work_piece, NULL };
    StreamBudget b;
    bool ok;

    ops.ctx = w;
    s_whole = jobs != MESHES_FRAME;
    stream_budget_start(&b, svcGetSystemTick(), s_whole ? 0 : FRAME_TICKS,
                        jobs == MESHES_ALL || !s_whole ? 0 : jobs);
    /* hitch-: whole, a load plans as it goes */
    ok = stream_work_prep(w, meshed, pcx, pcz, view, &b, &ops, s_whole ? NULL : work_prep);
    if (!s_job.on) /* opt-mesh (OPT-17): the scratch list back to the heap after a while idle */
        mesh_job_idle();
    return ok;
}

int meshes_job_edit(const int touched[WORLD_TOUCHED_MAX][2], int n, int now[WORLD_TOUCHED_MAX][2])
{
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
