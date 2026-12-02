#include <math.h>

#include "block.h"
#include "block_door.h"
#include "vill_work.h"
#include "world_coords.h"

/* vil- group: jobs from work blocks (vill_work.h). */

#define VA_MAX 48   /* villagers looked at in one pass */
#define CAND_PER 12 /* nearest work blocks kept for each */

typedef struct {
    int x, y, z, job;
    float d2;
} Cand;

static Cand s_cand[VA_MAX * CAND_PER];
static int s_ncand[VA_MAX];

int vill_work_job(int block)
{
    if (block == BLOCK_HAY_BALE)
        return VILL_GROWER;
    if (block_is_furnace(block))
        return VILL_FORGER;
    if (block == BLOCK_BOOKSHELF)
        return VILL_SCRIBE;
    if (block >= BLOCK_WOOL_WHITE && block <= BLOCK_WOOL_BLACK)
        return VILL_HERDER;
    return -1;
}

int vill_work_block(int job)
{
    switch (job) {
    case VILL_GROWER: return BLOCK_HAY_BALE;
    case VILL_FORGER: return BLOCK_FURNACE;
    case VILL_SCRIBE: return BLOCK_BOOKSHELF;
    default: return BLOCK_WOOL_WHITE;
    }
}

/* Is the whole box of chunks round (hx, hz) loaded? */
static bool loaded(const World *w, int hx, int hz)
{
    int cx, cz;

    for (cz = block_to_chunk(hz - VILL_WORK_REACH); cz <= block_to_chunk(hz + VILL_WORK_REACH); cz++)
        for (cx = block_to_chunk(hx - VILL_WORK_REACH); cx <= block_to_chunk(hx + VILL_WORK_REACH); cx++)
            if (world_chunk(w, cx, cz) == NULL)
                return false;
    return true;
}

static bool before(const Cand *a, const Cand *b)
{
    if (a->d2 != b->d2)
        return a->d2 < b->d2;
    if (a->y != b->y)
        return a->y < b->y;
    if (a->z != b->z)
        return a->z < b->z;
    return a->x < b->x;
}

/* Keep the work blocks of c's reach, the nearest CAND_PER, in list v. */
static void gather(const World *w, Cand *list, int *n, float hx, float hy, float hz)
{
    int x, y, z, bx = (int)floorf(hx), by = (int)floorf(hy), bz = (int)floorf(hz);

    *n = 0;
    for (y = by - VILL_WORK_DOWN; y <= by + VILL_WORK_UP; y++)
        for (z = bz - VILL_WORK_REACH; z <= bz + VILL_WORK_REACH; z++)
            for (x = bx - VILL_WORK_REACH; x <= bx + VILL_WORK_REACH; x++) {
                int job = vill_work_job(world_get(w, x, y, z)), k, worst = 0;
                Cand c;

                if (job < 0)
                    continue;
                c.x = x;
                c.y = y;
                c.z = z;
                c.job = job;
                c.d2 = ((float)x + 0.5f - hx) * ((float)x + 0.5f - hx) + ((float)y + 0.5f - hy) * ((float)y + 0.5f - hy) +
                       ((float)z + 0.5f - hz) * ((float)z + 0.5f - hz);
                if (*n < CAND_PER) {
                    list[(*n)++] = c;
                    continue;
                }
                for (k = 1; k < CAND_PER; k++)
                    if (before(&list[worst], &list[k]))
                        worst = k;
                if (before(&c, &list[worst]))
                    list[worst] = c;
            }
}

void vills_assign(Creatures *cs, const World *w)
{
    int idx[VA_MAX], nv = 0, k, v, got[VA_MAX], taken_x[VA_MAX], taken_y[VA_MAX], taken_z[VA_MAX], nt = 0;
    bool done[VA_MAX];

    for (k = 0; k < CREATURE_MAX && nv < VA_MAX; k++) {
        const Creature *c = &cs->c[k];
        const VillagePlan *p;
        float ix, iz, ox, oz, hx = c->x, hy = c->y, hz = c->z;

        if (!vill_is(c) || !world_chunk(w, block_to_chunk((int)floorf(c->x)), block_to_chunk((int)floorf(c->z))))
            continue;
        p = vill_plan_at(w->seed, c->x, c->z);
        if (p != NULL && vill_home(p, c->owner, &ox, &oz, &ix, &iz)) {
            hx = ix;
            hz = iz;
            hy = (float)p->b[c->owner].fy + 1.0f;
        }
        if (!loaded(w, (int)floorf(hx), (int)floorf(hz)))
            continue;
        gather(w, s_cand + nv * CAND_PER, &s_ncand[nv], hx, hy, hz);
        idx[nv] = k;
        done[nv] = false;
        got[nv] = VILL_JOBLESS;
        nv++;
    }
    for (;;) { /* the nearest pair of a villager and a free work block, till none is left */
        const Cand *best = NULL;
        int bv = -1, i, t;

        for (v = 0; v < nv; v++) {
            if (done[v])
                continue;
            for (i = 0; i < s_ncand[v]; i++) {
                const Cand *c = &s_cand[v * CAND_PER + i];

                for (t = 0; t < nt; t++)
                    if (taken_x[t] == c->x && taken_y[t] == c->y && taken_z[t] == c->z)
                        break;
                if (t < nt)
                    continue;
                if (best == NULL || before(c, best)) {
                    best = c;
                    bv = v;
                }
            }
        }
        if (best == NULL)
            break;
        done[bv] = true;
        got[bv] = best->job;
        taken_x[nt] = best->x;
        taken_y[nt] = best->y;
        taken_z[nt++] = best->z;
    }
    for (v = 0; v < nv; v++)
        cs->c[idx[v]].collar = (uint8_t)got[v];
}
