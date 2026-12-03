#include "ruins.h"

#include <stdlib.h>
#include <string.h>

#include "block.h"
#include "gen_state.h"
#include "structure_templates.h"
#include "terrain.h"
#include "ruins_internal.h"
#include "terrain_noise.h"
#include "village.h"

/* Planning and building ruins (see ruins.h). Like villages, a ruin is a pure
 * function of the seed and its region. */

#define RUIN_CHANCE 55       /* percent of regions that try to have a ruin */
#define BAND_LO RUIN_MARGIN  /* the middle is chosen from this far in ... */
#define BAND_SPAN 128        /* ... over this many blocks */
#define VILLAGE_AWAY 72      /* no ruin this near a village's middle */
#define SPREAD 4             /* most the ground may rise or fall under one */
#define MIN_VISIBLE 5        /* columns with stone showing above the ground */
#define MOSS_LAND 40         /* percent of stones that are mossy */
#define MOSS_SEA 55
#define WEB_ODDS 3           /* itm-: one inside corner of a land ruin in this many has a cobweb */

int ruin_column_cap(const RuinPlan *p, int lx, int lz)
{
    const RuinShape *s = ruin_shape(p->shape);
    int ax, az, hgt, r, cap;

    struct_unmap(s->w, s->d, p->rot, p->mirror, lx, lz, &ax, &az);
    hgt = ruin_shape_height(s, ax, az);
    if (hgt == 0)
        return 0;
    r = (int)(noise_hash(p->salt, lx, lz) >> 4);
    if (r % 5 == 0)
        return 0; /* this bit fell down */
    cap = hgt - (r >> 8) % (hgt / 2 + 2);
    return cap > 0 ? cap : 0;
}

/* hitch- (12-01): ruin_plan_spawn() in steps (ruins_internal.h). */
uint32_t ruin_base(uint32_t seed, int rx, int rz)
{
    return noise_hash(seed ^ 0x52554E53u, rx, rz);
}

bool ruin_chance(uint32_t base)
{
    return noise_hash(base, 1, 1) % 100 < RUIN_CHANCE;
}

void ruin_try_at(uint32_t base, int rx, int rz, int t, int *cx, int *cz)
{
    int size = RUIN_REGION_CHUNKS * CHUNK_SIZE;

    *cx = rx * size + BAND_LO + (int)(noise_hash(base, 2, t) % BAND_SPAN);
    *cz = rz * size + BAND_LO + (int)(noise_hash(base, 3, t) % BAND_SPAN);
}

/* Try one spot (cx, cz); true if a ruin fits and p is filled in. hitch-:
 * the ground (ruin_try_ground()), then the village (ruin_try_village()). */
bool ruin_try_ground(uint32_t seed, uint32_t base, int t, int cx, int cz, bool has_spawn,
                     int spx, int spz, RuinPlan *p)
{
    TerrainKind centre = terrain_column(seed, cx, cz).kind;
    const RuinShape *s;
    int x, z, W, D, lo = 999, hi = -1, visible = 0;

    if (centre != TERRAIN_PLAINS && centre != TERRAIN_HILLS && centre != TERRAIN_OCEAN)
        return false;
    memset(p, 0, sizeof *p);
    p->sea = centre == TERRAIN_OCEAN;
    p->shape = (uint8_t)(noise_hash(base, 10, t) % RUIN_SHAPE_COUNT);
    p->rot = (uint8_t)(noise_hash(base, 11, t) % 4);
    p->mirror = (uint8_t)(noise_hash(base, 12, t) & 1);
    p->salt = noise_hash(base, 13, t);
    p->sink = noise_hash(base, 14, t) % 4 == 0 ? 2 : 1;
    s = ruin_shape(p->shape);
    struct_footprint(s->w, s->d, p->rot, &W, &D);
    p->width = W;
    p->depth = D;
    p->x0 = cx - W / 2;
    p->z0 = cz - D / 2;
    if (has_spawn && spx >= p->x0 - 3 && spx < p->x0 + W + 3 && spz >= p->z0 - 3 && spz < p->z0 + D + 3)
        return false;
    for (z = 0; z < D; z++)
        for (x = 0; x < W; x++) {
            TerrainColumn col = terrain_column(seed, p->x0 + x, p->z0 + z);
            bool ok = p->sea ? col.kind == TERRAIN_OCEAN && col.height <= RUIN_SEA_DEEPEST
                             : col.kind == TERRAIN_PLAINS || col.kind == TERRAIN_HILLS;

            if (!ok)
                return false;
            p->gh[z * W + x] = (uint8_t)col.height;
            lo = col.height < lo ? col.height : lo;
            hi = col.height > hi ? col.height : hi;
        }
    if (hi - lo > SPREAD)
        return false;
    for (z = 0; z < D; z++)
        for (x = 0; x < W; x++)
            visible += ruin_column_cap(p, x, z) > p->sink;
    return visible >= MIN_VISIBLE;
}

bool ruin_try_village(uint32_t seed, int cx, int cz, RuinPlan *p)
{
    const VillagePlan *vp = village_get(seed, structure_floor_div(p->x0, VILLAGE_REGION_CHUNKS * CHUNK_SIZE),
                                        structure_floor_div(p->z0, VILLAGE_REGION_CHUNKS * CHUNK_SIZE));

    if (vp != NULL && abs(vp->cx - cx) < VILLAGE_AWAY && abs(vp->cz - cz) < VILLAGE_AWAY)
        return false;
    p->valid = true;
    return true;
}

bool ruin_plan_spawn(uint32_t seed, int rx, int rz, bool has_spawn, int sx, int sz, RuinPlan *out)
{
    uint32_t base = ruin_base(seed, rx, rz);
    int t;

    memset(out, 0, sizeof *out);
    if (!ruin_chance(base))
        return false;
    for (t = 0; t < RUIN_TRIES; t++) {
        int cx, cz;

        ruin_try_at(base, rx, rz, t, &cx, &cz);
        if (ruin_try_ground(seed, base, t, cx, cz, has_spawn, sx, sz, out) &&
            ruin_try_village(seed, cx, cz, out))
            return true;
    }
    memset(out, 0, sizeof *out);
    return false;
}

bool ruin_plan(uint32_t seed, int rx, int rz, RuinPlan *out)
{
    int sx = 0, sz = 0;
    bool has = structure_spawn(seed, &sx, &sz);

    return ruin_plan_spawn(seed, rx, rz, has, sx, sz, out);
}

/* ---- the cache ---- */

void ruin_cache_clear(void)
{
    GenState *g = gen_state();

    memset(g->ruin, 0, sizeof g->ruin);
    g->ruin_next = 0;
}

static int find(const GenState *g, uint32_t seed, int rx, int rz)
{
    int i;

    for (i = 0; i < GEN_RUINS; i++)
        if (g->ruin[i].used && g->ruin[i].seed == seed && g->ruin[i].rx == rx && g->ruin[i].rz == rz)
            return i;
    return -1;
}

/* The next entry, taken for region (rx, rz). */
static int take(GenState *g, uint32_t seed, int rx, int rz)
{
    int i = g->ruin_next;

    g->ruin_next = (g->ruin_next + 1) % GEN_RUINS;
    g->ruin[i].used = true;
    g->ruin[i].seed = seed;
    g->ruin[i].rx = rx;
    g->ruin[i].rz = rz;
    return i;
}

const RuinPlan *ruin_get(uint32_t seed, int rx, int rz)
{
    GenState *g = gen_state();
    int i = find(g, seed, rx, rz);

    if (i < 0) {
        i = take(g, seed, rx, rz);
        ruin_plan(seed, rx, rz, &g->ruin[i].plan);
        g->ruin_made++;
    }
    return g->ruin[i].plan.valid ? &g->ruin[i].plan : NULL;
}

/* hitch- (12-01): see ruins.h. */
bool ruin_cached(uint32_t seed, int rx, int rz)
{
    return find(gen_state(), seed, rx, rz) >= 0;
}

void ruin_cache_put(uint32_t seed, int rx, int rz, const RuinPlan *p)
{
    GenState *g = gen_state();
    int i = find(g, seed, rx, rz);

    g->ruin[i < 0 ? take(g, seed, rx, rz) : i].plan = *p;
}

int ruin_cache_made(void)
{
    return gen_state()->ruin_made;
}

/* itm-: does column (lx, lz)'s wall stand at height y? */
static bool wall_at(const RuinPlan *p, int lx, int lz, int y)
{
    int lo;

    if (lx < 0 || lx >= p->width || lz < 0 || lz >= p->depth)
        return false;
    lo = p->gh[lz * p->width + lx] + 1 - p->sink;
    return y >= lo && y < lo + ruin_column_cap(p, lx, lz);
}

/* itm-: a cobweb on the ground of column (lx, lz), now and then, if it
 * has no wall of its own and is an inside corner of two walls. */
static void web(const StructCanvas *cv, const RuinPlan *p, int lx, int lz)
{
    int y = p->gh[lz * p->width + lx] + 1, x = p->x0 + lx, z = p->z0 + lz, here;

    if (ruin_column_cap(p, lx, lz) != 0 || noise_hash(p->salt ^ 0x57454253u, lx, lz) % WEB_ODDS != 0 ||
        !(wall_at(p, lx - 1, lz, y) || wall_at(p, lx + 1, lz, y)) ||
        !(wall_at(p, lx, lz - 1, y) || wall_at(p, lx, lz + 1, y)))
        return;
    here = structure_canvas_get(cv, x, y, z);
    if (here == BLOCK_AIR || (block_is_plant(here) && here != BLOCK_SUGAR_CANE))
        structure_canvas_set(cv, x, y, z, BLOCK_COBWEB);
}

void ruin_apply(const StructCanvas *cv, const RuinPlan *p)
{
    int lx, lz, ly;
    int moss = p->sea ? MOSS_SEA : MOSS_LAND;

    if (!p->valid || p->x0 >= cv->x0 + cv->w || p->x0 + p->width <= cv->x0 ||
        p->z0 >= cv->z0 + cv->d || p->z0 + p->depth <= cv->z0)
        return;
    for (lz = 0; lz < p->depth; lz++)
        for (lx = 0; lx < p->width; lx++) {
            int cap, gh = p->gh[lz * p->width + lx];

            if (p->x0 + lx < cv->x0 || p->x0 + lx >= cv->x0 + cv->w ||
                p->z0 + lz < cv->z0 || p->z0 + lz >= cv->z0 + cv->d)
                continue;
            cap = ruin_column_cap(p, lx, lz);
            for (ly = 0; ly < cap; ly++) {
                bool mossy = (int)(noise_hash(p->salt ^ 0x6D6F7373u, lx + 64 * ly, lz) % 100) < moss;
                structure_canvas_set(cv, p->x0 + lx, gh + 1 - p->sink + ly, p->z0 + lz,
                                     mossy ? BLOCK_MOSSY_COBBLESTONE : BLOCK_COBBLESTONE);
            }
            if (!p->sea) /* itm-: none under water */
                web(cv, p, lx, lz);
        }
}
