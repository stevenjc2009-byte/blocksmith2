#include <math.h>
#include <string.h>

#include "pet.h"
#include "terrain_noise.h"
#include "vill.h"
#include "world_coords.h"

/* vil- group: making the villagers of the villages round the player (vill.h). */

#define PLACE_SALT 0x2B8E61D5u

Creature *vill_make(Creatures *cs, const World *w, int x, int z, int job, int house, uint32_t rng)
{
    float y;
    Creature *c;

    if (world_chunk(w, block_to_chunk(x), block_to_chunk(z)) == NULL || !pet_spot(w, x, z, false, &y))
        return NULL;
    c = creatures_room(cs, w, (float)x + 0.5f, (float)z + 0.5f);
    if (c == NULL)
        return NULL;
    memset(c, 0, sizeof *c);
    c->live = true;
    c->kind = CREATURE_VILLAGER;
    c->x = (float)x + 0.5f;
    c->y = y;
    c->z = (float)z + 0.5f;
    c->yaw = (float)((rng >> 16) % 360u) * 0.017453293f;
    c->aim = c->yaw;
    c->t = -1.0f;
    c->lit_age = CREATURE_LIGHT_REFRESH;
    c->rng = rng | 1u;
    c->collar = (uint8_t)job;
    c->owner = (uint8_t)house;
    return c;
}

/* Has house of the village about (mx, mz) its villager? */
static bool housed(const Creatures *cs, int house, float mx, float mz)
{
    int k;

    for (k = 0; k < CREATURE_MAX; k++) {
        const Creature *c = &cs->c[k];

        if (vill_is(c) && c->owner == house && fabsf(c->x - mx) <= VILL_OWN && fabsf(c->z - mz) <= VILL_OWN)
            return true;
    }
    return false;
}

static int region_of(int c)
{
    return c < 0 ? -((-c - 1) / VILLAGE_REGION_CHUNKS) - 1 : c / VILLAGE_REGION_CHUNKS;
}

int vills_keep(Creatures *cs, const World *w, float px, float pz)
{
    int side = 2 * VILL_RING + 1, cell, cx, cz, rx, rz, i, n = 0, made = 0;
    bool first = cs->vill_turn < (unsigned)(side * side);
    float mx, mz, d2, ox, oz, ix, iz;
    const VillagePlan *vp;

    cell = (int)(cs->vill_turn % (unsigned)(side * side));
    cs->vill_turn++;
    cx = block_to_chunk((int)floorf(px)) + cell % side - VILL_RING;
    cz = block_to_chunk((int)floorf(pz)) + cell / side - VILL_RING;
    if (world_chunk(w, cx, cz) == NULL)
        return 0;
    /* A village's middle in this chunk, its plan already made (never planned here: a hitch). */
    rx = region_of(cx);
    rz = region_of(cz);
    if (!village_cached(w->seed, rx, rz) || (vp = village_get(w->seed, rx, rz)) == NULL || !vp->valid ||
        block_to_chunk(vp->cx) != cx || block_to_chunk(vp->cz) != cz)
        return 0;
    mx = (float)vp->cx + 0.5f;
    mz = (float)vp->cz + 0.5f;
    d2 = (mx - px) * (mx - px) + (mz - pz) * (mz - pz);
    if (d2 > VILL_MAKE_FAR * VILL_MAKE_FAR || (!first && d2 < VILL_NEAR * VILL_NEAR))
        return 0;
    for (i = 0; i < vp->nbuild && n < VILL_PER_VILLAGE; i++) {
        if (!vill_home(vp, i, &ox, &oz, &ix, &iz))
            continue;
        if (!housed(cs, i, mx, mz) &&
            vill_make(cs, w, (int)floorf(ox), (int)floorf(oz), VILL_JOBLESS, i,
                      noise_hash(w->seed ^ PLACE_SALT, vp->cx + i, vp->cz)) != NULL)
            made++, cs->vill_job_t = 0.0f; /* its job from its work block, at once */
        n++;
    }
    return made;
}
