#include "village.h"

#include <string.h>

#include "gen_state.h"
#include "structure.h"
#include "structure_templates.h"

/* The village plan wrapper, the plan cache and the door helper (see
 * village.h), split from village.c to keep each file short. */

bool village_plan(uint32_t seed, int rx, int rz, VillagePlan *out)
{
    int sx = 0, sz = 0;
    bool has = structure_spawn(seed, &sx, &sz);

    return village_plan_spawn(seed, rx, rz, has, sx, sz, out);
}

/* ---- the cache ---- */

void village_cache_clear(void)
{
    GenState *g = gen_state();

    memset(g->village, 0, sizeof g->village);
    g->village_next = 0;
}

static int find(const GenState *g, uint32_t seed, int rx, int rz)
{
    int i;

    for (i = 0; i < GEN_VILLAGES; i++)
        if (g->village[i].used && g->village[i].seed == seed && g->village[i].rx == rx && g->village[i].rz == rz)
            return i;
    return -1;
}

/* The next entry, taken for region (rx, rz). */
static int take(GenState *g, uint32_t seed, int rx, int rz)
{
    int i = g->village_next;

    g->village_next = (g->village_next + 1) % GEN_VILLAGES;
    g->village[i].used = true;
    g->village[i].seed = seed;
    g->village[i].rx = rx;
    g->village[i].rz = rz;
    return i;
}

const VillagePlan *village_get(uint32_t seed, int rx, int rz)
{
    GenState *g = gen_state();
    int i = find(g, seed, rx, rz);

    if (i < 0) {
        i = take(g, seed, rx, rz);
        village_plan(seed, rx, rz, &g->village[i].plan);
        g->village_made++;
    }
    return g->village[i].plan.valid ? &g->village[i].plan : NULL;
}

/* hitch- (12-01): see village.h. */
bool village_cached(uint32_t seed, int rx, int rz)
{
    return find(gen_state(), seed, rx, rz) >= 0;
}

void village_cache_put(uint32_t seed, int rx, int rz, const VillagePlan *p)
{
    GenState *g = gen_state();
    int i = find(g, seed, rx, rz);

    g->village[i < 0 ? take(g, seed, rx, rz) : i].plan = *p;
}

int village_cache_made(void)
{
    return gen_state()->village_made;
}

bool village_door_outside(const VillageBuilding *b, int *x, int *z)
{
    const Template *t = template_get(b->tmpl);
    int lx, lz, fx = 0, fz = 0;

    if (t == NULL || t->door_x < 0)
        return false;
    struct_map(t->w, t->d, b->rot, b->mirror, t->door_x, t->d - 1, &lx, &lz);
    switch (b->rot & 3) {
    case 0: fz = 1; break;
    case 1: fx = -1; break;
    case 2: fz = -1; break;
    default: fx = 1; break;
    }
    *x = b->x0 + lx + fx;
    *z = b->z0 + lz + fz;
    return true;
}
