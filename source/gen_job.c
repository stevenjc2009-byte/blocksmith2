#include "gen_job.h"

#include <string.h>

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

static struct {
    int stage, rx, rz, t, cx, cz, k, n;
    SiteGrid grid; /* its own: a plan made meanwhile fills the shared one */
    Ctx c;
    VillagePlan plan;
} s_v;

static struct {
    int stage, rx, rz, t, cx, cz, sx, sz;
    bool has_spawn;
    uint32_t base;
    RuinPlan plan;
} s_r;

static uint32_t s_seed;
static bool s_have; /* s_seed set */

void gen_job_reset(void)
{
    s_v.stage = V_OFF;
    s_r.stage = R_OFF;
}

/* ---- a village (village_plan_spawn() a step at a time) ---- */

static void village_done(bool ok)
{
    if (ok)
        s_v.plan.valid = true;
    else
        memset(&s_v.plan, 0, sizeof s_v.plan);
    village_cache_put(s_seed, s_v.rx, s_v.rz, &s_v.plan);
    s_v.stage = V_OFF;
}

static void village_begin(int rx, int rz)
{
    int sx = 0, sz = 0;
    bool has = structure_spawn(s_seed, &sx, &sz);

    s_v.rx = rx;
    s_v.rz = rz;
    s_v.t = 0;
    s_v.stage = V_TRY;
    if (!village_start(&s_v.c, s_seed, rx, rz, has, sx, sz, &s_v.plan))
        village_done(false);
}


static void village_step(void)
{
    switch (s_v.stage) {
    case V_TRY:
        if (s_v.t == VILLAGE_TRIES)
            village_done(false);
        else if (village_try_land(&s_v.c, s_v.rx, s_v.rz, s_v.t, &s_v.cx, &s_v.cz) &&
                 village_site_head(&s_v.c, s_v.cx, s_v.cz)) {
            s_v.n = site_grid_begin(&s_v.grid, s_seed, s_v.cx, s_v.cz);
            s_v.k = 0;
            s_v.stage = V_SITE;
        } else
            s_v.t++;
        return;
    case V_SITE:
        site_grid_piece(&s_v.grid, s_v.k++);
        if (s_v.k == s_v.n)
            s_v.stage = V_TAIL;
        return;
    default:
        site_use(&s_v.grid); /* the shared grid, as site_load() would leave it */
        occ_clear(); /* as village_site_head() left it, if anyone planned since */
        if (village_site_tail(&s_v.c, s_v.cx, s_v.cz)) {
            village_done(true);
            return;
        }
        s_v.t++;
        s_v.stage = V_TRY;
        return;
    }
}

/* ---- a ruin (ruin_plan_spawn() a step at a time) ---- */

static void ruin_done(bool ok)
{
    if (!ok)
        memset(&s_r.plan, 0, sizeof s_r.plan);
    ruin_cache_put(s_seed, s_r.rx, s_r.rz, &s_r.plan);
    s_r.stage = R_OFF;
}

static void ruin_begin(int rx, int rz)
{
    s_r.rx = rx;
    s_r.rz = rz;
    s_r.t = 0;
    s_r.base = ruin_base(s_seed, rx, rz);
    s_r.sx = s_r.sz = 0;
    s_r.has_spawn = structure_spawn(s_seed, &s_r.sx, &s_r.sz);
    memset(&s_r.plan, 0, sizeof s_r.plan);
    s_r.stage = R_TRY;
    if (!ruin_chance(s_r.base))
        ruin_done(false);
}

/* A try's ground; then (a piece of its own, after the village it looks at
 * is planned in pieces too) its village. */
static void ruin_step(void)
{
    const int vsize = VILLAGE_REGION_CHUNKS * CHUNK_SIZE;
    int vrx, vrz;

    if (s_r.stage == R_TRY) {
        if (s_r.t == RUIN_TRIES) {
            ruin_done(false);
            return;
        }
        ruin_try_at(s_r.base, s_r.rx, s_r.rz, s_r.t, &s_r.cx, &s_r.cz);
        if (ruin_try_ground(s_seed, s_r.base, s_r.t, s_r.cx, s_r.cz, s_r.has_spawn, s_r.sx, s_r.sz,
                            &s_r.plan))
            s_r.stage = R_VILLAGE;
        else
            s_r.t++;
        return;
    }
    vrx = structure_floor_div(s_r.plan.x0, vsize);
    vrz = structure_floor_div(s_r.plan.z0, vsize);
    if (!village_cached(s_seed, vrx, vrz)) {
        village_begin(vrx, vrz);
        return;
    }
    if (ruin_try_village(s_seed, s_r.cx, s_r.cz, &s_r.plan)) {
        ruin_done(true);
        return;
    }
    s_r.t++;
    s_r.stage = R_TRY;
}

/* ---- what a chunk needs ---- */

/* A region (regions rc chunks wide) round chunk (cx, cz) with no plan in
 * its cache, in (*rx, *rz); false if none. */
static bool missing(int cx, int cz, int rc, bool ruin, int *rx, int *rz)
{
    int size = rc * CHUNK_SIZE, x, z;
    int x0 = structure_floor_div(cx * CHUNK_SIZE - REACH, size);
    int x1 = structure_floor_div(cx * CHUNK_SIZE + CHUNK_SIZE - 1 + REACH, size);
    int z0 = structure_floor_div(cz * CHUNK_SIZE - REACH, size);
    int z1 = structure_floor_div(cz * CHUNK_SIZE + CHUNK_SIZE - 1 + REACH, size);

    for (z = z0; z <= z1; z++)
        for (x = x0; x <= x1; x++)
            if (!(ruin ? ruin_cached(s_seed, x, z) : village_cached(s_seed, x, z))) {
                *rx = x;
                *rz = z;
                return true;
            }
    return false;
}

bool gen_job_prep(uint32_t seed, int cx, int cz)
{
    int rx, rz;

    if (!s_have || seed != s_seed) {
        gen_job_reset();
        s_seed = seed;
        s_have = true;
    }
    if (s_v.stage != V_OFF) { /* first: a ruin may be waiting on it */
        village_step();
        return false;
    }
    if (s_r.stage != R_OFF) {
        ruin_step();
        return false;
    }
    /* ruins before villages: a ruin's plan looks at a village, which may
     * push one of the chunk's own out of the cache */
    if (missing(cx, cz, RUIN_REGION_CHUNKS, true, &rx, &rz)) {
        ruin_begin(rx, rz);
        return false;
    }
    if (missing(cx, cz, VILLAGE_REGION_CHUNKS, false, &rx, &rz)) {
        village_begin(rx, rz);
        return false;
    }
    return true;
}
