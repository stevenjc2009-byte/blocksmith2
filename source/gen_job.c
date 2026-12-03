#include "gen_job.h"

#include <string.h>

#include "gen_state.h"
#include "ruins_internal.h"
#include "structure.h"
#include "trees.h"
#include "village_internal.h"

/* hitch- (12-01): a new chunk's plans over frames (gen_job.h). Each piece
 * calls one step of village_plan_spawn() (village_internal.h) or of
 * ruin_plan_spawn() (ruins_internal.h), in the same order they do. */

/* How far past a chunk its generation looks at plans: trees_blocked() for
 * trunks up to TREES_REACH outside it, on a grid of TREES_CELL jittered
 * within a cell (trees.c looks one cell further each way). */
#define REACH (TREES_REACH + 2 * TREES_CELL)

enum { V_OFF, V_TRY, V_SITE, V_TAIL };
enum { R_OFF, R_TRY, R_VILLAGE };

void gen_job_reset(void)
{
    GenJob *j = &gen_state()->job;

    j->v.stage = V_OFF;
    j->r.stage = R_OFF;
}

/* ---- a village (village_plan_spawn() a step at a time) ---- */

static void village_done(GenJob *j, bool ok)
{
    if (ok)
        j->v.plan.valid = true;
    else
        memset(&j->v.plan, 0, sizeof j->v.plan);
    village_cache_put(j->seed, j->v.rx, j->v.rz, &j->v.plan);
    j->v.stage = V_OFF;
}

static void village_begin(GenJob *j, int rx, int rz)
{
    int sx = 0, sz = 0;
    bool has = structure_spawn(j->seed, &sx, &sz);

    j->v.rx = rx;
    j->v.rz = rz;
    j->v.t = 0;
    j->v.stage = V_TRY;
    if (!village_start(&j->v.c, j->seed, rx, rz, has, sx, sz, &j->v.plan))
        village_done(j, false);
}


static void village_step(GenJob *j)
{
    switch (j->v.stage) {
    case V_TRY:
        if (j->v.t == VILLAGE_TRIES)
            village_done(j, false);
        else if (village_try_land(&j->v.c, j->v.rx, j->v.rz, j->v.t, &j->v.cx, &j->v.cz) &&
                 village_site_head(&j->v.c, j->v.cx, j->v.cz)) {
            j->v.n = site_grid_begin(&j->v.grid, j->seed, j->v.cx, j->v.cz);
            j->v.k = 0;
            j->v.stage = V_SITE;
        } else
            j->v.t++;
        return;
    case V_SITE:
        site_grid_piece(&j->v.grid, j->v.k++);
        if (j->v.k == j->v.n)
            j->v.stage = V_TAIL;
        return;
    default:
        site_use(&j->v.grid); /* the shared grid, as site_load() would leave it */
        occ_clear(&j->v.c); /* as village_site_head() left it, if anyone planned since */
        if (village_site_tail(&j->v.c, j->v.cx, j->v.cz)) {
            village_done(j, true);
            return;
        }
        j->v.t++;
        j->v.stage = V_TRY;
        return;
    }
}

/* ---- a ruin (ruin_plan_spawn() a step at a time) ---- */

static void ruin_done(GenJob *j, bool ok)
{
    if (!ok)
        memset(&j->r.plan, 0, sizeof j->r.plan);
    ruin_cache_put(j->seed, j->r.rx, j->r.rz, &j->r.plan);
    j->r.stage = R_OFF;
}

static void ruin_begin(GenJob *j, int rx, int rz)
{
    j->r.rx = rx;
    j->r.rz = rz;
    j->r.t = 0;
    j->r.base = ruin_base(j->seed, rx, rz);
    j->r.sx = j->r.sz = 0;
    j->r.has_spawn = structure_spawn(j->seed, &j->r.sx, &j->r.sz);
    memset(&j->r.plan, 0, sizeof j->r.plan);
    j->r.stage = R_TRY;
    if (!ruin_chance(j->r.base))
        ruin_done(j, false);
}

/* A try's ground; then (a piece of its own, after the village it looks at
 * is planned in pieces too) its village. */
static void ruin_step(GenJob *j)
{
    const int vsize = VILLAGE_REGION_CHUNKS * CHUNK_SIZE;
    int vrx, vrz;

    if (j->r.stage == R_TRY) {
        if (j->r.t == RUIN_TRIES) {
            ruin_done(j, false);
            return;
        }
        ruin_try_at(j->r.base, j->r.rx, j->r.rz, j->r.t, &j->r.cx, &j->r.cz);
        if (ruin_try_ground(j->seed, j->r.base, j->r.t, j->r.cx, j->r.cz, j->r.has_spawn, j->r.sx, j->r.sz,
                            &j->r.plan))
            j->r.stage = R_VILLAGE;
        else
            j->r.t++;
        return;
    }
    vrx = structure_floor_div(j->r.plan.x0, vsize);
    vrz = structure_floor_div(j->r.plan.z0, vsize);
    if (!village_cached(j->seed, vrx, vrz)) {
        village_begin(j, vrx, vrz);
        return;
    }
    if (ruin_try_village(j->seed, j->r.cx, j->r.cz, &j->r.plan)) {
        ruin_done(j, true);
        return;
    }
    j->r.t++;
    j->r.stage = R_TRY;
}

/* ---- what a chunk needs ---- */

/* A region (regions rc chunks wide) round chunk (cx, cz) with no plan in
 * its cache, in (*rx, *rz); false if none. */
static bool missing(const GenJob *j, int cx, int cz, int rc, bool ruin, int *rx, int *rz)
{
    int size = rc * CHUNK_SIZE, x, z;
    int x0 = structure_floor_div(cx * CHUNK_SIZE - REACH, size);
    int x1 = structure_floor_div(cx * CHUNK_SIZE + CHUNK_SIZE - 1 + REACH, size);
    int z0 = structure_floor_div(cz * CHUNK_SIZE - REACH, size);
    int z1 = structure_floor_div(cz * CHUNK_SIZE + CHUNK_SIZE - 1 + REACH, size);

    for (z = z0; z <= z1; z++)
        for (x = x0; x <= x1; x++)
            if (!(ruin ? ruin_cached(j->seed, x, z) : village_cached(j->seed, x, z))) {
                *rx = x;
                *rz = z;
                return true;
            }
    return false;
}

bool gen_job_prep(uint32_t seed, int cx, int cz)
{
    GenJob *j = &gen_state()->job;
    int rx, rz;

    if (!j->have || seed != j->seed) {
        gen_job_reset();
        j->seed = seed;
        j->have = true;
    }
    if (j->v.stage != V_OFF) { /* first: a ruin may be waiting on it */
        village_step(j);
        return false;
    }
    if (j->r.stage != R_OFF) {
        ruin_step(j);
        return false;
    }
    /* ruins before villages: a ruin's plan looks at a village, which may
     * push one of the chunk's own out of the cache */
    if (missing(j, cx, cz, RUIN_REGION_CHUNKS, true, &rx, &rz)) {
        ruin_begin(j, rx, rz);
        return false;
    }
    if (missing(j, cx, cz, VILLAGE_REGION_CHUNKS, false, &rx, &rz)) {
        village_begin(j, rx, rz);
        return false;
    }
    return true;
}
