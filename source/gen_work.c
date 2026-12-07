#include "gen_work.h"

#include <stddef.h>
#include <string.h>

#include "chunk_state.h"
#include "gen_job.h"
#include "stream.h"
#include "structure.h"
#include "trees.h"
#include "under.h"
#include "worldgen.h"

/* core- (12-03): the land worker's queue (gen_work.h). */

static int state(const GenWorkJob *j)
{
    return __atomic_load_n(&j->state, __ATOMIC_ACQUIRE);
}

static void set_state(GenWorkJob *j, int s)
{
    __atomic_store_n(&j->state, s, __ATOMIC_RELEASE);
}

/* Take an asked for job: only one thread's call is true. */
static bool take_asked(GenWorkJob *j, int s)
{
    int was = GEN_WORK_ASKED;

    return __atomic_compare_exchange_n(&j->state, &was, s, false, __ATOMIC_ACQ_REL, __ATOMIC_RELAXED);
}

/* Of the jobs in state s, the one asked for first. Orders are compared as
 * a difference, so they may go round past 2^32. */
static GenWorkJob *first(GenWork *q, int s)
{
    GenWorkJob *best = NULL;
    int i;

    for (i = 0; i < GEN_WORK_JOBS; i++) {
        GenWorkJob *j = &q->job[i];

        if (state(j) == s && (best == NULL || (int32_t)(j->order - best->order) < 0))
            best = j;
    }
    return best;
}

void gen_work_init(GenWork *q)
{
    memset(q, 0, sizeof *q);
}

/* ---- the game's thread ---- */

bool gen_work_room(const GenWork *q)
{
    int i;

    for (i = 0; i < GEN_WORK_JOBS; i++)
        if (state(&q->job[i]) == GEN_WORK_FREE)
            return true;
    return false;
}

bool gen_work_ask(GenWork *q, uint32_t seed, int dim, int cx, int cz)
{
    GenWorkJob *j = first(q, GEN_WORK_FREE);

    if (j == NULL)
        return false;
    j->order = q->next++;
    j->seed = seed;
    j->dim = dim;
    j->cx = cx;
    j->cz = cz;
    j->made = false;
    j->plans = 0;
    set_state(j, GEN_WORK_ASKED);
    return true;
}

bool gen_work_pending(const GenWork *q, uint32_t seed, int dim, int cx, int cz)
{
    int i;

    for (i = 0; i < GEN_WORK_JOBS; i++) {
        const GenWorkJob *j = &q->job[i];

        if (state(j) != GEN_WORK_FREE && j->cx == cx && j->cz == cz && j->seed == seed && j->dim == dim)
            return true;
    }
    return false;
}

GenWorkJob *gen_work_done(GenWork *q)
{
    return first(q, GEN_WORK_DONE);
}

void gen_work_free(GenWorkJob *j)
{
    set_state(j, GEN_WORK_FREE);
}

bool gen_work_wanted(const GenWorkJob *j, const World *w, int pcx, int pcz, int view)
{
    return j->seed == w->seed && j->dim == w->dim && world_chunk(w, j->cx, j->cz) == NULL &&
           stream_ring(j->cx, j->cz, pcx, pcz) <= stream_view(view) + 1;
}

void gen_work_drop(GenWork *q, const World *w, int pcx, int pcz, int view)
{
    int i;

    for (i = 0; i < GEN_WORK_JOBS; i++) {
        GenWorkJob *j = &q->job[i];

        if (state(j) == GEN_WORK_ASKED && !gen_work_wanted(j, w, pcx, pcz, view))
            take_asked(j, GEN_WORK_FREE); /* false: the worker just began it */
    }
}

void gen_work_give(const GenWorkJob *j, World *w)
{
    int i;

    for (i = 0; i < j->plans; i++) /* first: the world's watch may look for villagers' homes */
        village_cache_put(j->seed, j->plan[i].rx, j->plan[i].rz, &j->plan[i].plan);
    world_load_made(w, j->cx, j->cz, &j->chunk);
}

void gen_work_drain(GenWork *q, void (*wait)(void *ctx), void *ctx)
{
    int i;

    __atomic_store_n(&q->stop, 1, __ATOMIC_RELEASE);
    for (i = 0; i < GEN_WORK_JOBS; i++) {
        GenWorkJob *j = &q->job[i];

        if (state(j) == GEN_WORK_FREE || take_asked(j, GEN_WORK_FREE))
            continue;
        while (state(j) == GEN_WORK_RUNNING)
            wait(ctx);
        gen_work_free(j);
    }
    __atomic_store_n(&q->stop, 0, __ATOMIC_RELEASE);
}

/* ---- the worker's thread ---- */

GenWorkJob *gen_work_claim(GenWork *q)
{
    GenWorkJob *j;

    while ((j = first(q, GEN_WORK_ASKED)) != NULL)
        if (take_asked(j, GEN_WORK_RUNNING)) /* false: the game took it back */
            return j;
    return NULL;
}

/* The village plans chunk (cx, cz) was made with: those of the regions
 * gen_job_prep() had in the worker's cache for it. */
static void keep_plans(GenWorkJob *j)
{
    const int size = VILLAGE_REGION_CHUNKS * CHUNK_SIZE;
    int reach = GEN_JOB_REACH, x, z;
    int x0 = structure_floor_div(j->cx * CHUNK_SIZE - reach, size);
    int x1 = structure_floor_div(j->cx * CHUNK_SIZE + CHUNK_SIZE - 1 + reach, size);
    int z0 = structure_floor_div(j->cz * CHUNK_SIZE - reach, size);
    int z1 = structure_floor_div(j->cz * CHUNK_SIZE + CHUNK_SIZE - 1 + reach, size);

    for (z = z0; z <= z1; z++)
        for (x = x0; x <= x1 && j->plans < GEN_WORK_PLANS; x++) {
            const VillagePlan *p = village_get(j->seed, x, z);

            j->plan[j->plans].rx = x;
            j->plan[j->plans].rz = z;
            if (p != NULL)
                j->plan[j->plans].plan = *p;
            else
                memset(&j->plan[j->plans].plan, 0, sizeof *p); /* no village there */
            j->plans++;
        }
}

void gen_work_make(GenWork *q, GenWorkJob *j)
{
    bool stop = false;

    memset(&j->chunk, 0, sizeof j->chunk);
    if (dim_info(j->dim)->gen != NULL) { /* DIM-1: a dimension's own ground */
        dim_info(j->dim)->gen(&j->chunk, j->seed, j->cx, j->cz);
        j->made = true;
    } else {
        while (!(stop = __atomic_load_n(&q->stop, __ATOMIC_ACQUIRE)) &&
               !gen_job_prep(j->seed, j->cx, j->cz))
            ;
        if (!stop) {
            world_gen_chunk(&j->chunk, j->seed, j->cx, j->cz);
            keep_plans(j);
            j->made = true;
        }
    }
    set_state(j, GEN_WORK_DONE);
}

bool gen_work_step(GenWork *q)
{
    GenWorkJob *j = gen_work_claim(q);

    if (j == NULL)
        return false;
    gen_work_make(q, j);
    return true;
}
