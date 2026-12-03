#include <pthread.h>
#include <stdlib.h>
#include <string.h>

#include "gen_job.h"
#include "gen_state.h"
#include "stream_gen.h"
#include "structure.h"
#include "test.h"
#include "under.h"

/* core- group: the stream with a worker (stream_gen.h): what is asked for
 * and when, what is taken in, what is meshed, and, with a real second
 * thread, that the land is the land the game makes alone. */

#define MOST_FRAMES 4000
#define VIEW 3

static GenWork s_q;
static GenState s_own;
static World s_w, s_d;
static bool s_meshed[WORLD_SLOTS][WORLD_SLOTS];
static uint64_t s_now;
static uint64_t s_cost; /* what a piece costs on the clock */
static int s_busy, s_bx, s_bz, s_pieces, s_took, s_begun, s_bad, s_kicks;

static uint64_t o_now(void *ctx)
{
    (void)ctx;
    return s_now;
}

static bool o_busy(void *ctx)
{
    (void)ctx;
    return s_busy > 0;
}

static void o_load(void *ctx, int cx, int cz)
{
    (void)ctx;
    (void)cx;
    (void)cz;
    s_bad++; /* never: the worker's are taken */
}

static void o_begin(void *ctx, int cx, int cz)
{
    const World *w = ctx;
    int dx, dz;

    for (dz = -1; dz <= 1; dz++)
        for (dx = -1; dx <= 1; dx++)
            s_bad += world_chunk(w, cx + dx, cz + dz) == NULL; /* a neighbour missing: faces shown */
    s_bad += s_meshed[world_slot(cz)][world_slot(cx)];
    s_meshed[world_slot(cz)][world_slot(cx)] = true;
    s_busy = 3; /* a mesh is three pieces */
    s_bx = cx;
    s_bz = cz;
    s_begun++;
}

static bool o_piece(void *ctx)
{
    (void)ctx;
    s_busy--;
    s_pieces++;
    s_now += s_cost;
    return true;
}

static void o_take(void *ctx, const GenWorkJob *j)
{
    World *w = ctx;

    s_bad += !j->made || world_chunk(w, j->cx, j->cz) != NULL;
    s_meshed[world_slot(j->cz)][world_slot(j->cx)] = false;
    gen_work_give(j, w);
    s_took++;
    s_now += s_cost;
}

static void o_kick(void *ctx)
{
    (void)ctx;
    s_kicks++;
}

static const StreamGenOps *ops(void)
{
    static StreamGenOps o;

    o.ops.now = o_now;
    o.ops.busy = o_busy;
    o.ops.load = o_load;
    o.ops.begin = o_begin;
    o.ops.piece = o_piece;
    o.ops.ctx = &s_w;
    o.take = o_take;
    o.kick = o_kick;
    return &o;
}

static void start(uint32_t seed)
{
    gen_work_init(&s_q);
    memset(&s_own, 0, sizeof s_own);
    world_release(&s_w);
    world_init(&s_w, seed);
    memset(s_meshed, 0, sizeof s_meshed);
    structure_cache_clear();
    s_busy = s_pieces = s_took = s_begun = s_bad = s_kicks = 0;
    s_cost = 1;
}

/* The fake worker makes n chunks; below, whose chunks are quick to make. */
static void work(int n)
{
    gen_state_use(&s_own);
    while (n-- > 0 && gen_work_step(&s_q))
        ;
    gen_state_use(NULL);
}

static void frame(int pcx, int pcz, int view, uint64_t ticks, int most)
{
    StreamBudget b;

    stream_put_away(&s_w, pcx, pcz, view);
    stream_budget_start(&b, s_now, ticks, most);
    CHECK_EQ_INT(stream_gen(&s_w, s_meshed, pcx, pcz, view, &b, ops(), &s_q), 1);
}

static int all_there(int pcx, int pcz, int view)
{
    int dx, dz, n = 0, v = view + 1;

    for (dz = -v; dz <= v; dz++)
        for (dx = -v; dx <= v; dx++) {
            bool in = abs(dx) <= view && abs(dz) <= view;

            n += world_chunk(&s_w, pcx + dx, pcz + dz) == NULL;
            n += in && !s_meshed[world_slot(pcz + dz)][world_slot(pcx + dx)];
        }
    return n == 0;
}

/* Nothing loaded: asked for in stream_next()'s order, as many as there are
 * places, none twice. */
static void sg_order(void)
{
    static bool none[WORLD_SLOTS][WORLD_SLOTS];
    StreamJob job;
    int i, cx, cz;

    start(9);
    s_w.dim = UNDER_BELOW;
    world_release(&s_d);
    world_init(&s_d, 9);
    s_d.dim = UNDER_BELOW;
    memset(none, 1, sizeof none); /* loads only */
    for (i = 0; i < 49; i++) {
        CHECK_EQ_INT(stream_next(&s_d, none, 5, -7, 2, &job) && job.kind == STREAM_LOAD, 1);
        CHECK_EQ_INT(stream_gen_load(&s_w, &s_q, 5, -7, 2, &cx, &cz), 1);
        CHECK_EQ_INT(cx, job.cx);
        CHECK_EQ_INT(cz, job.cz);
        world_load(&s_d, cx, cz);
        world_load(&s_w, cx, cz);
    }
    CHECK_EQ_INT(stream_gen_load(&s_w, &s_q, 5, -7, 2, &cx, &cz), 0);
    start(9);
    s_w.dim = UNDER_BELOW;
    frame(5, -7, 2, 0, 1);
    CHECK_EQ_INT(s_kicks, 1);
    CHECK_EQ_INT(gen_work_room(&s_q), 0);
    CHECK_EQ_INT(gen_work_pending(&s_q, 9, UNDER_BELOW, 5, -7), 1);
    for (i = 0; i < GEN_WORK_JOBS; i++)
        CHECK_EQ_INT(gen_work_pending(&s_q, 9, UNDER_BELOW, s_q.job[i].cx, s_q.job[i].cz) &&
                         stream_ring(s_q.job[i].cx, s_q.job[i].cz, 5, -7) <= 1 &&
                         (i == 0 || s_q.job[i].cx != s_q.job[i - 1].cx || s_q.job[i].cz != s_q.job[i - 1].cz),
                     1);
    frame(5, -7, 2, 0, 1); /* nothing made: nothing asked again */
    CHECK_EQ_INT(s_kicks, 1);
    CHECK_EQ_INT(s_took, 0);
    frame(50, 50, 2, 0, 1); /* walked off: asked afresh there, the old dropped */
    CHECK_EQ_INT(gen_work_pending(&s_q, 9, UNDER_BELOW, 5, -7), 0);
    CHECK_EQ_INT(gen_work_pending(&s_q, 9, UNDER_BELOW, 50, 50), 1);
    CHECK_EQ_INT(s_kicks, 2);
}

/* A walk, the worker making up to n chunks a frame: everything round the
 * player comes, each mesh with its neighbours there, each frame within its
 * budget; what it walked away from is never put in the world. */
static void sg_walk(int n)
{
    int f, frames = 0, over = 0, stalled = 0;

    start(31);
    s_w.dim = UNDER_BELOW;
    for (f = 0; f < 160; f++) {
        int at = s_took + s_pieces, want = !all_there(f / 20, 0, VIEW);

        frame(f / 20, 0, VIEW, 0, 4);
        over += s_took + s_pieces - at > 4;
        stalled += want && f > 1 && s_took + s_pieces == at;
        work(n);
    }
    for (; frames < MOST_FRAMES && !all_there(8, 0, VIEW); frames++) {
        work(n);
        frame(8, 0, VIEW, 0, 4);
    }
    CHECK_EQ_INT(frames < MOST_FRAMES, 1);
    CHECK_EQ_INT(over, 0);
    CHECK_EQ_INT(stalled < 40, 1);
    CHECK_EQ_INT(s_bad, 0);
    frame(8, 0, VIEW, 0, 4);
    CHECK_EQ_INT(gen_work_room(&s_q), 1); /* nothing left to ask for */
    CHECK_EQ_INT(s_took > 81, 1);         /* it did walk into new land */
}

/* Neither the chunks nor the meshes wait for the other: with both always
 * ready, they take turns. */
static void sg_turns(void)
{
    int f, t0, p0, cx, cz;

    start(31);
    s_w.dim = UNDER_BELOW;
    for (cz = -4; cz <= 4; cz++) /* rings 0 to 4 there: 49 meshes can be built */
        for (cx = -4; cx <= 4; cx++)
            world_load(&s_w, cx, cz);
    frame(0, 0, 5, 0, 1); /* and rings 5 and 6 asked for */
    t0 = s_took;
    p0 = s_pieces;
    for (f = 0; f < 6; f++) {
        work(GEN_WORK_JOBS);
        frame(0, 0, 5, 0, 4);
    }
    CHECK_EQ_INT(s_took - t0, 12); /* two of four pieces a frame each */
    CHECK_EQ_INT(s_pieces - p0, 12);
    /* by time: the first piece always runs, then none past the time */
    s_cost = 10;
    t0 = s_took + s_pieces;
    work(GEN_WORK_JOBS);
    frame(0, 0, 5, 7, 0);
    CHECK_EQ_INT(s_took + s_pieces - t0, 1);
}

/* Chunks half made when the world goes are never in the next. */
static void sg_leave(void)
{
    start(31);
    s_w.dim = UNDER_BELOW;
    frame(0, 0, VIEW, 0, 4);
    work(2); /* two done, two asked for */
    gen_work_drain(&s_q, NULL, NULL);
    world_release(&s_w);
    world_init(&s_w, 32);
    memset(s_meshed, 0, sizeof s_meshed);
    frame(0, 0, VIEW, 0, 4);
    CHECK_EQ_INT(s_took, 0);
    CHECK_EQ_INT(gen_work_pending(&s_q, 32, UNDER_OVER, 0, 0), 1);
    /* the same without a drain (the seed is looked at too) */
    start(31);
    s_w.dim = UNDER_BELOW;
    frame(0, 0, VIEW, 0, 4);
    work(2);
    s_w.seed = 32;
    frame(0, 0, VIEW, 0, 4);
    CHECK_EQ_INT(s_took, 0);
    /* a chunk given up half way (made false) is not taken in */
    start(31);
    s_w.dim = UNDER_BELOW;
    frame(0, 0, VIEW, 0, 1);
    work(1);
    gen_work_done(&s_q)->made = false;
    frame(0, 0, VIEW, 0, 1);
    CHECK_EQ_INT(s_took, 0);
    CHECK_EQ_INT(gen_work_pending(&s_q, 31, UNDER_BELOW, 0, 0), 1); /* asked for again */
}

/* ---- a real second thread ---- */

static int s_quit;
static VillagePlan s_want;

static void *thread(void *arg)
{
    (void)arg;
    gen_state_use(&s_own);
    while (!__atomic_load_n(&s_quit, __ATOMIC_ACQUIRE))
        if (!gen_work_step(&s_q))
            sched_yield();
    return NULL;
}

static void wait_thread(void *ctx)
{
    (void)ctx;
    sched_yield();
}

/* The land of 10 seeds made by the thread while this one plans and makes
 * land of its own, as a game's villagers and saved chunks have it do: every
 * chunk is the one world_load() makes. Left (drained) with chunks being
 * made before each next seed. */
static void sg_thread(void)
{
    static const uint32_t seeds[10] = { 2026u, 1u, 77u, 12345u, 99u, 4294967295u, 5u, 31u, 808u, 4242u };
    pthread_t th;
    const VillagePlan *got;
    int i, bad = 0, chunks = 0, left = 0, mine = 0;

    start(0);
    s_quit = 0;
    CHECK_EQ_INT(pthread_create(&th, NULL, thread, NULL), 0);
    for (i = 0; i < 10; i++) {
        uint32_t other = seeds[(i + 1) % 10];
        int pcx = i % 2 ? 11 : 24 * i, pcz = i % 3 ? 12 : -24, cx, cz;
        long spins = 0;

        world_release(&s_w);
        world_init(&s_w, seeds[i]);
        world_release(&s_d);
        world_init(&s_d, seeds[i]);
        s_w.dim = s_d.dim = i == 6 ? UNDER_BELOW : UNDER_OVER;
        memset(s_meshed, 0, sizeof s_meshed);
        s_busy = 0;
        structure_cache_clear();
        while (!all_there(pcx, pcz, 2) && spins++ < 200000L) {
            StreamBudget b;

            stream_budget_start(&b, s_now, 0, 4);
            stream_gen(&s_w, s_meshed, pcx, pcz, 2, &b, ops(), &s_q);
            if (spins % 64 == 0 && spins < 64 * 20) { /* this thread makes land too */
                cx = 24 * (int)(spins / 64) + 11;
                village_plan(other, cx / 24, 0, &s_want);
                got = village_get(other, cx / 24, 0);
                bad += got != NULL ? memcmp(got, &s_want, sizeof s_want) != 0 : s_want.valid;
                mine++;
            }
            sched_yield();
        }
        for (cz = pcz - 3; cz <= pcz + 3; cz++)
            for (cx = pcx - 3; cx <= pcx + 3; cx++) {
                const Chunk *a = world_chunk(&s_w, cx, cz), *d;

                world_load(&s_d, cx, cz);
                d = world_chunk(&s_d, cx, cz);
                bad += a == NULL || d == NULL || memcmp(a, d, sizeof *a) != 0;
                chunks++;
            }
        stream_gen_mesh(&s_w, s_meshed, pcx, pcz, 2, &cx, &cz);
        while (gen_work_ask(&s_q, seeds[i], s_w.dim, 500 + chunks, left))
            left++;
        gen_work_drain(&s_q, wait_thread, NULL);
        for (cx = 0; cx < GEN_WORK_JOBS; cx++)
            bad += __atomic_load_n(&s_q.job[cx].state, __ATOMIC_ACQUIRE) != GEN_WORK_FREE;
    }
    __atomic_store_n(&s_quit, 1, __ATOMIC_RELEASE);
    pthread_join(th, NULL);
    CHECK_EQ_INT(chunks, 490);
    CHECK_EQ_INT(left, 40);
    CHECK_EQ_INT(mine > 10, 1);
    CHECK_EQ_INT(bad, 0);
    CHECK_EQ_INT(s_bad, 0);
}

void test_stream_gen(void)
{
    sg_order();
    sg_walk(1);
    sg_walk(4);
    sg_turns();
    sg_leave();
    sg_thread();
    world_release(&s_w);
    world_release(&s_d);
    world_init(&s_w, 0);
    world_init(&s_d, 0);
    structure_cache_clear();
    gen_job_reset();
}
