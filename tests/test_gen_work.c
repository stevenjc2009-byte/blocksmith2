#include <stdlib.h>
#include <string.h>

#include "block.h"
#include "gen_job.h"
#include "gen_state.h"
#include "gen_work.h"
#include "structure.h"
#include "test.h"
#include "under.h"
#include "worldgen.h"

/* core- group: the land worker's queue (gen_work.h), with the worker played
 * by the test: which chunk it makes, that each is the chunk the game makes
 * itself, and that one not wanted any more never reaches a world. */

static GenWork s_q;
static GenState s_own; /* the worker's land state */
static World s_w, s_d;

/* A call of the worker's, with its own state as its thread has. */
static GenWorkJob *w_claim(void)
{
    return gen_work_claim(&s_q);
}

static void w_make(GenWorkJob *j)
{
    gen_state_use(&s_own);
    gen_work_make(&s_q, j);
    gen_state_use(NULL);
}

static int w_step(void)
{
    GenWorkJob *j = w_claim();

    if (j != NULL)
        w_make(j);
    return j != NULL;
}

static void start(uint32_t seed)
{
    gen_work_init(&s_q);
    world_release(&s_w);
    world_init(&s_w, seed);
}

static int count(int state)
{
    int i, n = 0;

    for (i = 0; i < GEN_WORK_JOBS; i++)
        n += s_q.job[i].state == state;
    return n;
}

/* ---- the queue ---- */

static void gw_order(void)
{
    GenWorkJob *a, *b, *c;
    int i;

    start(1);
    CHECK_EQ_INT(gen_work_room(&s_q), 1);
    CHECK_EQ_INT(gen_work_done(&s_q) == NULL, 1);
    CHECK_EQ_INT(w_claim() == NULL, 1);
    for (i = 0; i < GEN_WORK_JOBS; i++)
        CHECK_EQ_INT(gen_work_ask(&s_q, 1, UNDER_BELOW, i, -i), 1);
    CHECK_EQ_INT(gen_work_room(&s_q), 0);
    CHECK_EQ_INT(gen_work_ask(&s_q, 1, UNDER_BELOW, 9, 9), 0); /* full: said so, none pushed out */
    CHECK_EQ_INT(gen_work_pending(&s_q, 1, UNDER_BELOW, 9, 9), 0);
    for (i = 0; i < GEN_WORK_JOBS; i++)
        CHECK_EQ_INT(gen_work_pending(&s_q, 1, UNDER_BELOW, i, -i), 1);
    CHECK_EQ_INT(gen_work_pending(&s_q, 2, UNDER_BELOW, 0, 0), 0); /* another world's */
    CHECK_EQ_INT(gen_work_pending(&s_q, 1, UNDER_OVER, 0, 0), 0);
    /* begun in the order asked for ... */
    a = w_claim();
    b = w_claim();
    c = w_claim();
    CHECK_EQ_INT(a->cx, 0);
    CHECK_EQ_INT(b->cx, 1);
    CHECK_EQ_INT(c->cx, 2);
    CHECK_EQ_INT(count(GEN_WORK_RUNNING), 3);
    /* ... done in any: only done ones are handed over, the first asked for first */
    w_make(c);
    CHECK_EQ_INT(gen_work_done(&s_q) == c, 1);
    w_make(a);
    CHECK_EQ_INT(gen_work_done(&s_q) == a, 1);
    CHECK_EQ_INT(gen_work_pending(&s_q, 1, UNDER_BELOW, 0, 0), 1); /* done, not taken yet */
    gen_work_free(a);
    CHECK_EQ_INT(gen_work_pending(&s_q, 1, UNDER_BELOW, 0, 0), 0);
    CHECK_EQ_INT(gen_work_done(&s_q) == c, 1);
    /* a place freed is asked again behind those waiting */
    CHECK_EQ_INT(gen_work_ask(&s_q, 1, UNDER_BELOW, 7, 7), 1);
    CHECK_EQ_INT(w_claim()->cx, 3);
    CHECK_EQ_INT(w_claim()->cx, 7);
    CHECK_EQ_INT(w_claim() == NULL, 1);
    /* the order's count goes round */
    gen_work_init(&s_q);
    s_q.next = 0xFFFFFFFFu;
    gen_work_ask(&s_q, 1, UNDER_BELOW, 0, 0);
    gen_work_ask(&s_q, 1, UNDER_BELOW, 1, 0);
    CHECK_EQ_INT(w_claim()->cx, 0);
}

/* Asked for, then walked away from: what is not begun is never made; what
 * is begun is finished and not wanted. */
static void gw_drop(void)
{
    GenWorkJob *run, *j;

    start(1);
    gen_work_ask(&s_q, 1, UNDER_OVER, 0, 0);
    gen_work_ask(&s_q, 1, UNDER_OVER, 4, 0);
    gen_work_ask(&s_q, 1, UNDER_OVER, 5, 0);
    gen_work_ask(&s_q, 1, UNDER_OVER, 3, 0);
    run = w_claim();
    CHECK_EQ_INT(run->cx, 0);
    gen_work_drop(&s_q, &s_w, 0, 0, 3); /* ring 5 is past view + 1; ring 4 is not */
    CHECK_EQ_INT(count(GEN_WORK_ASKED), 2);
    CHECK_EQ_INT(gen_work_pending(&s_q, 1, UNDER_OVER, 5, 0), 0);
    CHECK_EQ_INT(gen_work_pending(&s_q, 1, UNDER_OVER, 4, 0), 1);
    world_load(&s_w, 3, 0); /* loaded some other way meanwhile */
    gen_work_drop(&s_q, &s_w, 0, 0, 3);
    CHECK_EQ_INT(gen_work_pending(&s_q, 1, UNDER_OVER, 3, 0), 0);
    gen_work_drop(&s_q, &s_w, 60, 0, 3); /* far off */
    CHECK_EQ_INT(count(GEN_WORK_ASKED), 0);
    CHECK_EQ_INT(count(GEN_WORK_RUNNING), 1); /* the worker's: not touched */
    w_make(run);
    j = gen_work_done(&s_q);
    CHECK_EQ_INT(j == run, 1);
    CHECK_EQ_INT(gen_work_wanted(j, &s_w, 60, 0, 3), 0);
    CHECK_EQ_INT(gen_work_wanted(j, &s_w, 0, 0, 3), 1);
    CHECK_EQ_INT(gen_work_wanted(j, &s_w, 4, 4, 3), 1);
    CHECK_EQ_INT(gen_work_wanted(j, &s_w, 5, 0, 3), 0);
    world_load(&s_w, 0, 0);
    CHECK_EQ_INT(gen_work_wanted(j, &s_w, 0, 0, 3), 0); /* loaded since: an edit there must stay */
}

/* Another world, or another dimension of it: never handed over. */
static void gw_world(void)
{
    GenWorkJob *j;

    start(1);
    gen_work_ask(&s_q, 1, UNDER_OVER, 0, 0);
    gen_work_ask(&s_q, 1, UNDER_OVER, 1, 0);
    w_step();
    j = gen_work_done(&s_q);
    CHECK_EQ_INT(gen_work_wanted(j, &s_w, 0, 0, 3), 1);
    s_w.dim = UNDER_BELOW;
    CHECK_EQ_INT(gen_work_wanted(j, &s_w, 0, 0, 3), 0);
    gen_work_drop(&s_q, &s_w, 0, 0, 3);
    CHECK_EQ_INT(count(GEN_WORK_ASKED), 0);
    s_w.dim = UNDER_OVER;
    CHECK_EQ_INT(gen_work_wanted(j, &s_w, 0, 0, 3), 1);
    s_w.seed = 2;
    CHECK_EQ_INT(gen_work_wanted(j, &s_w, 0, 0, 3), 0);
}

/* ---- leaving ---- */

static GenWorkJob *s_running;
static int s_waits, s_stop_seen;

/* The worker finishes while the game waits, on the third look. */
static void wait_make(void *ctx)
{
    (void)ctx;
    s_stop_seen = s_q.stop;
    if (++s_waits == 3)
        w_make(s_running);
}

static void gw_drain(void)
{
    int i;

    start(5);
    structure_cache_clear();
    memset(&s_own, 0, sizeof s_own);
    for (i = 0; i < GEN_WORK_JOBS; i++)
        gen_work_ask(&s_q, 5, UNDER_OVER, i, 0);
    w_step();
    memset(&s_own, 0, sizeof s_own); /* nothing planned: it stops before it plans */
    s_running = w_claim();
    s_waits = s_stop_seen = 0;
    gen_work_drain(&s_q, wait_make, NULL);
    CHECK_EQ_INT(s_waits, 3); /* waited till the worker let go, and no longer */
    CHECK_EQ_INT(s_stop_seen, 1);
    CHECK_EQ_INT(s_running->made, 0);  /* given up, not made to the end */
    CHECK_EQ_INT(s_own.village[0].used, 0);
    CHECK_EQ_INT(count(GEN_WORK_FREE), GEN_WORK_JOBS);
    CHECK_EQ_INT(s_q.stop, 0); /* the next world's are made */
    CHECK_EQ_INT(w_step(), 0); /* nothing left asked for */
    CHECK_EQ_INT(gen_work_done(&s_q) == NULL, 1);
    s_waits = 0;
    gen_work_drain(&s_q, wait_make, NULL); /* none running: no wait */
    CHECK_EQ_INT(s_waits, 0);
    gen_work_ask(&s_q, 5, UNDER_OVER, 0, 0);
    CHECK_EQ_INT(w_step(), 1);
    CHECK_EQ_INT(gen_work_done(&s_q)->made, 1);
}

/* ---- the chunks ---- */

/* Chunk (cx, cz) through the worker is the whole chunk the game makes, and
 * the world counts it as any other load. */
static void same(uint32_t seed, int dim, int cx, int cz)
{
    GenWorkJob *j;
    const Chunk *a, *b;

    s_w.seed = s_d.seed = seed;
    s_w.dim = s_d.dim = dim;
    CHECK_EQ_INT(gen_work_ask(&s_q, seed, dim, cx, cz), 1);
    CHECK_EQ_INT(w_step(), 1);
    j = gen_work_done(&s_q);
    CHECK_EQ_INT(j != NULL && j->made, 1);
    if (j == NULL)
        return;
    gen_work_give(j, &s_w);
    gen_work_free(j);
    world_load(&s_d, cx, cz);
    a = world_chunk(&s_w, cx, cz);
    b = world_chunk(&s_d, cx, cz);
    CHECK_EQ_INT(a != NULL && b != NULL && memcmp(a, b, sizeof *a) == 0, 1);
    CHECK_EQ_INT(world_chunk_changed(&s_w, cx, cz), 0);
}

static void gw_same(void)
{
    /* as test_gen_golden.c's: spawns, seas, mountains, villages, far off */
    static const struct {
        uint32_t seed;
        int cx, cz;
    } k[10] = { { 2026u, -2, -2 }, { 2026u, 17, -9 }, { 1u, -2, -2 },     { 1u, -40, 33 },    { 77u, 5, -3 },
                { 77u, 250, -300 }, { 12345u, -2, -2 }, { 12345u, 60, 61 }, { 4294967295u, 0, 0 }, { 99u, 23, -25 } };
    int i, x, z;

    start(1);
    world_release(&s_d);
    world_init(&s_d, 1);
    memset(&s_own, 0, sizeof s_own);
    /* slots start full of rubbish: none may be left */
    memset(s_w.pool, 0x5A, sizeof s_w.pool);
    memset(s_d.pool, 0x5A, sizeof s_d.pool);
    for (i = 0; i < 10; i++)
        for (z = 0; z < 4; z++)
            for (x = 0; x < 4; x++) {
                same(k[i].seed, UNDER_OVER, k[i].cx + x, k[i].cz + z);
                if (x == 0)
                    same(k[i].seed, UNDER_BELOW, k[i].cx + x, k[i].cz + z);
            }
}

/* The game's thread plans one village, a piece at a time, while the worker
 * makes chunks that plan others between every two of its pieces: each has
 * its own state, so both come out as made alone. */
static void gw_apart(void)
{
    static Chunk alone, between;
    static VillagePlan want;
    const VillagePlan *got;
    int cx, n = 0, plans = 0;

    for (cx = 0; cx < 4; cx++) { /* a region's middle: its village plans */
        structure_cache_clear();
        gen_job_reset();
        memset(&alone, 0, sizeof alone);
        world_gen_chunk(&alone, 2026u, 24 * cx + 11, 11);
        village_plan(2026u, cx, 0, &want);
        start(2026u);
        structure_cache_clear();
        memset(&s_own, 0, sizeof s_own);
        while (n < 3000 && !gen_job_prep(2026u, 24 * cx + 11, 11)) {
            gen_work_ask(&s_q, 77u, UNDER_OVER, 24 * n + 11, 11);
            w_step();
            gen_work_free(gen_work_done(&s_q));
            n++;
        }
        memset(&between, 0, sizeof between);
        world_gen_chunk(&between, 2026u, 24 * cx + 11, 11);
        CHECK_EQ_INT(memcmp(&alone, &between, sizeof alone), 0);
        got = village_get(2026u, cx, 0);
        plans += got != NULL;
        CHECK_EQ_INT(got != NULL ? memcmp(got, &want, sizeof want) == 0 : !want.valid, 1);
    }
    CHECK_EQ_INT(n > 100 && n < 3000, 1); /* the worker did run between, and held nothing up */
    CHECK_EQ_INT(plans > 0, 1); /* and there was a village to spoil */
    CHECK_EQ_INT(gen_state() != &s_own, 1);
}

/* The village's plan comes with the chunk, so the villagers (who are never
 * made by planning: vill_spawn.c) find it in the game's own cache. */
static void gw_plans(void)
{
    static VillagePlan want;
    GenWorkJob *j;
    const VillagePlan *got;
    int made;

    start(2026u);
    structure_cache_clear();
    memset(&s_own, 0, sizeof s_own);
    gen_work_ask(&s_q, 2026u, UNDER_OVER, 11, 11);
    gen_work_ask(&s_q, 2026u, UNDER_OVER, 24, 24); /* on a corner: four regions */
    w_step();
    w_step();
    j = gen_work_done(&s_q);
    CHECK_EQ_INT(j->plans, 1);
    CHECK_EQ_INT(village_cached(2026u, 0, 0), 0);
    gen_work_give(j, &s_w);
    gen_work_free(j);
    CHECK_EQ_INT(village_cached(2026u, 0, 0), 1);
    j = gen_work_done(&s_q);
    CHECK_EQ_INT(j->plans, 4);
    gen_work_give(j, &s_w);
    CHECK_EQ_INT(village_cached(2026u, 1, 1), 1);
    CHECK_EQ_INT(village_cached(2026u, 0, 1), 1);
    made = village_cache_made();
    got = village_get(2026u, 0, 0);
    village_plan(2026u, 0, 0, &want);
    CHECK_EQ_INT(got != NULL ? memcmp(got, &want, sizeof want) == 0 : !want.valid, 1);
    CHECK_EQ_INT(village_cache_made() - made, 0);
}

/* ---- a saved chunk ---- */

static int s_store_asked;

static bool st_load(void *ctx, Chunk *c, int cx, int cz)
{
    (void)ctx;
    s_store_asked++;
    if (cx != 0 || cz != 0)
        return false;
    memset(c->blocks, BLOCK_STONE, sizeof c->blocks);
    return true;
}

static bool st_save(void *ctx, const Chunk *c, int cx, int cz)
{
    (void)ctx;
    (void)c;
    (void)cx;
    (void)cz;
    return true;
}

static void gw_saved(void)
{
    WorldStore store = { st_load, st_save, NULL };
    GenWorkJob *j;
    int i;

    start(1);
    world_set_store(&s_w, &store);
    gen_work_ask(&s_q, 1, UNDER_OVER, 0, 0);
    gen_work_ask(&s_q, 1, UNDER_OVER, 1, 0);
    s_store_asked = 0;
    w_step();
    w_step();
    CHECK_EQ_INT(s_store_asked, 0); /* never by the worker */
    for (i = 0; i < 2; i++) {
        j = gen_work_done(&s_q);
        gen_work_give(j, &s_w);
        gen_work_free(j);
    }
    CHECK_EQ_INT(s_store_asked, 2);
    CHECK_EQ_INT(world_get(&s_w, 3, 120, 3), BLOCK_STONE);  /* the save's */
    CHECK_EQ_INT(world_get(&s_w, 19, 120, 3), BLOCK_AIR);   /* not saved: the seed's */
    CHECK_EQ_INT(world_get(&s_w, 19, 0, 3) != BLOCK_AIR, 1);
    world_set_store(&s_w, NULL);
}

void test_gen_work(void)
{
    gw_order();
    gw_drop();
    gw_world();
    gw_drain();
    gw_same();
    gw_apart();
    gw_plans();
    gw_saved();
    world_release(&s_w);
    world_release(&s_d);
    world_init(&s_w, 0);
    world_init(&s_d, 0);
}
