#include <stdlib.h>
#include <string.h>

#include "chunk_mesh.h"
#include "mesh_job.h"
#include "mesh_pack.h"
#include "seed.h"
#include "stream_work.h"
#include "test.h"
#include "world.h"

/* fps- (12-01): stream_work() (stream_work.h) walking seed 2026 east, a few
 * pieces a frame, as meshes.c runs it with a time: every frame but a move's
 * last does exactly the most it may, everything round the player ends up
 * loaded and meshed, and every mesh as built whole. */

#define MOST 4 /* pieces a frame */

static World s_w;

typedef struct {
    MeshJob job;
    bool meshed[WORLD_SLOTS][WORLD_SLOTS];
    int live, built, wrong;
} Walk;

static void *w_room(void *ctx, size_t bytes, int cx, int cz)
{
    (void)cx;
    (void)cz;
    ((Walk *)ctx)->live++;
    return malloc(bytes);
}

static void w_release(void *ctx, void *p)
{
    if (p) {
        ((Walk *)ctx)->live--;
        free(p);
    }
}

static void w_flush(void *ctx, const void *p, size_t bytes)
{
    (void)ctx;
    (void)p;
    (void)bytes;
}

static const MeshJobOps k_job_ops = { w_room, w_release, w_flush, NULL };

static MeshJobOps job_ops(Walk *k)
{
    MeshJobOps o = k_job_ops;

    o.ctx = k;
    return o;
}

static uint64_t w_now(void *ctx)
{
    (void)ctx;
    return 0;
}

static bool w_busy(void *ctx)
{
    return ((Walk *)ctx)->job.on;
}

static void w_load(void *ctx, int cx, int cz)
{
    world_load(&s_w, cx, cz);
    ((Walk *)ctx)->meshed[world_slot(cz)][world_slot(cx)] = false;
}

static void w_begin(void *ctx, int cx, int cz)
{
    Walk *k = ctx;
    const Chunk *nb[NB_COUNT];

    world_neighbours(&s_w, cx, cz, nb);
    mesh_job_start(&k->job, world_chunk(&s_w, cx, cz), nb, cx, cz);
    k->meshed[world_slot(cz)][world_slot(cx)] = true;
}

/* The finished job's blocks' mesh, as built whole and packed? */
static bool same(const MeshJob *j)
{
    const Chunk *nb[NB_COUNT];
    const Chunk *c;
    float ox = (float)(j->cx * CHUNK_SIZE), oz = (float)(j->cz * CHUNK_SIZE);
    int faces, n, q;
    MeshVertex *v;
    PackedVertex *p;
    bool ok;

    world_neighbours(&s_w, j->cx, j->cz, nb);
    c = world_chunk(&s_w, j->cx, j->cz);
    faces = chunk_mesh_count(c, nb);
    v = malloc((size_t)(faces + 1) * MESH_FACE_VERTS * sizeof *v);
    p = malloc((size_t)(faces + 1) * MESH_QUAD_VERTS * sizeof *p);
    n = chunk_mesh_build(c, nb, ox, oz, v, faces * MESH_FACE_VERTS);
    q = n > 0 ? mesh_pack(v, n, ox, oz, p) : 0;
    ok = j->verts == q && (q == 0 || memcmp(j->mesh, p, (size_t)q * sizeof *p) == 0);
    free(v);
    free(p);
    return ok;
}

static bool w_piece(void *ctx)
{
    Walk *k = ctx;
    MeshJobOps o = job_ops(k);

    if (!mesh_job_step(&k->job, &o))
        return true;
    k->wrong += k->job.result != MESHES_BUILT || !same(&k->job);
    k->built++;
    w_release(k, k->job.mesh);
    w_release(k, k->job.water);
    return true;
}

static const StreamWorkOps k_ops = { w_now, w_busy, w_load, w_begin, w_piece, NULL };

/* Frames until nothing is left round (pcx, pcz); *over counts frames that
 * ran more than MOST pieces, *short those but the last that ran fewer. */
static int frames_to_settle(Walk *k, int pcx, int pcz, int *over, int *under)
{
    StreamWorkOps ops = k_ops;
    StreamBudget b;
    StreamJob next;
    int frames = 0, i, j;

    ops.ctx = k;
    stream_budget_start(&b, 0, 0, MOST);
    for (;;) {
        stream_put_away(&s_w, pcx, pcz, STREAM_VIEW_DEFAULT);
        for (j = 0; j < WORLD_SLOTS; j++)
            for (i = 0; i < WORLD_SLOTS; i++)
                if (!stream_keep_mesh(&s_w, i, j, pcx, pcz, STREAM_VIEW_DEFAULT))
                    k->meshed[j][i] = false;
        if (!k->job.on && !stream_next(&s_w, k->meshed, pcx, pcz, STREAM_VIEW_DEFAULT, &next))
            return frames;
        if (frames > 0 && b.done < MOST)
            (*under)++; /* the frame before had room and work left */
        stream_budget_start(&b, 0, 0, MOST);
        CHECK_EQ_INT(stream_work(&s_w, k->meshed, pcx, pcz, STREAM_VIEW_DEFAULT, &b, &ops), 1);
        *over += b.done > MOST;
        if (++frames > 100000)
            return frames;
    }
}

/* Everything out to ring view + 1 loaded, out to ring view meshed. */
static int unsettled(const Walk *k, int pcx, int pcz)
{
    int cx, cz, bad = 0;

    for (cz = pcz - 4; cz <= pcz + 4; cz++)
        for (cx = pcx - 4; cx <= pcx + 4; cx++) {
            bool in = cx >= pcx - 3 && cx <= pcx + 3 && cz >= pcz - 3 && cz <= pcz + 3;

            bad += !world_chunk(&s_w, cx, cz);
            bad += in && !k->meshed[world_slot(cz)][world_slot(cx)];
        }
    return bad;
}

void test_mesh_job_walk(void)
{
    static Walk k;
    uint32_t seed = 0;
    int step, over = 0, under = 0, frames, built;

    CHECK_EQ_INT(seed_from_text("2026", &seed), 1);
    world_init(&s_w, seed);
    memset(&k, 0, sizeof k);
    frames = frames_to_settle(&k, 0, 0, &over, &under);
    CHECK_EQ_INT(k.built, 49);
    CHECK_EQ_INT(frames > (81 + 49 * 3) / MOST && frames < 4000, 1); /* each mesh 3 pieces or more */
    CHECK_EQ_INT(unsettled(&k, 0, 0), 0);
    for (step = 1; step <= 3; step++) { /* a chunk east at a time: 9 loads, 7 meshes */
        built = k.built;
        frames = frames_to_settle(&k, step, 0, &over, &under);
        CHECK_EQ_INT(k.built - built, 7);
        CHECK_EQ_INT(frames > (9 + 7 * 3) / MOST && frames < 400, 1);
        CHECK_EQ_INT(unsettled(&k, step, 0), 0);
    }
    CHECK_EQ_INT(over, 0);
    CHECK_EQ_INT(under, 0);
    CHECK_EQ_INT(k.wrong, 0);
    CHECK_EQ_INT(k.live, 0);
}
