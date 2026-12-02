#include <math.h>

#include "terrain_noise.h"
#include "vill.h"
#include "vill_work.h"
#include "world_coords.h"

/* vil- group: villagers' jobs, homes, days and nights (vill.h). Making
 * them is vill_spawn.c. */

#define JOB_SALT 0x7C15A2E3u

static const char *const k_name[VILL_JOBS] = { "GROWER", "FORGER", "SCRIBE", "HERDER" };
static const float k_tint[VILL_JOBS][3] = {
    { 0.36f, 0.68f, 0.30f }, /* grower: green */
    { 0.50f, 0.34f, 0.22f }, /* forger: brown */
    { 0.30f, 0.44f, 0.86f }, /* scribe: blue */
    { 0.82f, 0.30f, 0.26f }, /* herder: red */
};

bool vill_is(const Creature *c)
{
    return c->live && c->kind == CREATURE_VILLAGER;
}

const char *vill_job_name(int job)
{
    return job >= 0 && job < VILL_JOBS ? k_name[job] : "";
}

void vill_job_tint(int job, float rgb[3])
{
    int k;

    for (k = 0; k < 3; k++)
        rgb[k] = job >= 0 && job < VILL_JOBS ? k_tint[job][k] : 1.0f;
}

int vill_house_job(const VillagePlan *p, int n)
{
    return (int)((noise_hash(JOB_SALT, p->cx, p->cz) + (uint32_t)n) % VILL_JOBS);
}

bool vill_home(const VillagePlan *p, int house, float *ox, float *oz, float *ix, float *iz)
{
    int x, z, fx = 0, fz = 0;

    if (house < 0 || house >= p->nbuild || !village_door_outside(&p->b[house], &x, &z))
        return false;
    switch (p->b[house].rot & 3) { /* the way out, as village_door_outside() */
    case 0: fz = 1; break;
    case 1: fx = -1; break;
    case 2: fz = -1; break;
    default: fx = 1; break;
    }
    *ox = (float)x + 0.5f;
    *oz = (float)z + 0.5f;
    *ix = (float)(x - 2 * fx) + 0.5f; /* past the doorway */
    *iz = (float)(z - 2 * fz) + 0.5f;
    return true;
}

static int region_of(int c)
{
    return c < 0 ? -((-c - 1) / VILLAGE_REGION_CHUNKS) - 1 : c / VILLAGE_REGION_CHUNKS;
}

const VillagePlan *vill_plan_at(uint32_t seed, float x, float z)
{
    int rx = region_of(block_to_chunk((int)floorf(x))), rz = region_of(block_to_chunk((int)floorf(z))), dx, dz;

    /* Its own region's and the ones round it (a village can be near a region's side). */
    for (dz = -1; dz <= 1; dz++)
        for (dx = -1; dx <= 1; dx++) {
            const VillagePlan *p;

            if (!village_cached(seed, rx + dx, rz + dz) || (p = village_get(seed, rx + dx, rz + dz)) == NULL ||
                !p->valid)
                continue;
            if (fabsf((float)p->cx + 0.5f - x) <= VILL_OWN && fabsf((float)p->cz + 0.5f - z) <= VILL_OWN)
                return p;
        }
    return NULL;
}

int vills_live(const Creatures *cs)
{
    int k, n = 0;

    for (k = 0; k < CREATURE_MAX; k++)
        n += vill_is(&cs->c[k]);
    return n;
}

static void go(Creature *c, float tx, float tz)
{
    c->aim = atan2f(tz - c->z, tx - c->x);
    c->speed = VILL_WALK_SPEED;
    c->walking = true;
    c->think = 1.0f;
}

static void stop(Creature *c)
{
    c->walking = false;
    c->speed = 0.0f;
    c->vx = c->vz = 0.0f;
    c->think = 1.0f; /* keeps it from choosing to wander */
}

static float dist(const Creature *c, float x, float z)
{
    return sqrtf((c->x - x) * (c->x - x) + (c->z - z) * (c->z - z));
}

/* Night: to the door spot, then in to the in spot, then still. */
static void night(Creature *c, float ox, float oz, float ix, float iz)
{
    if ((c->pet & VILL_GOING_IN) && dist(c, ix, iz) > 3.0f)
        c->pet &= (uint8_t)~VILL_GOING_IN; /* pushed off its way in: round by the door again */
    if (!(c->pet & VILL_GOING_IN)) {
        if (dist(c, ox, oz) <= VILL_AT)
            c->pet |= VILL_GOING_IN;
        else {
            go(c, ox, oz);
            return;
        }
    }
    if (dist(c, ix, iz) <= VILL_AT)
        stop(c);
    else
        go(c, ix, iz);
}

/* Day: out of its house in the morning, back toward the middle from far, else it wanders. */
static void day(Creature *c, const VillagePlan *p, bool home, float ox, float oz, float ix, float iz)
{
    float mx, mz;

    if (c->pet & VILL_GOING_IN) {
        c->pet &= (uint8_t)~VILL_GOING_IN;
        if (home)
            c->pet |= VILL_GOING_OUT; /* going out */
    }
    if ((c->pet & VILL_GOING_OUT) && home) {
        if (dist(c, ox, oz) > VILL_AT && dist(c, ix, iz) <= 3.0f) {
            go(c, ox, oz);
            return;
        }
        c->pet &= (uint8_t)~VILL_GOING_OUT;
        stop(c);
        c->think = 0.0f; /* out: chooses at once */
    }
    if (p == NULL)
        return;
    mx = (float)p->cx + 0.5f;
    mz = (float)p->cz + 0.5f;
    if (dist(c, mx, mz) > VILL_ROAM)
        go(c, mx, mz);
    else if (c->speed > 0.0f) { /* back: wanders again */
        c->speed = 0.0f;
        c->think = 0.0f;
    }
}

void vills_step(Creatures *cs, const World *w, bool is_night, int trading, float px, float pz, float dt)
{
    int k;

    if ((cs->vill_job_t -= dt) <= 0.0f) {
        cs->vill_job_t = VILL_JOB_EVERY;
        vills_assign(cs, w);
    }
    for (k = 0; k < CREATURE_MAX; k++) {
        Creature *c = &cs->c[k];
        const VillagePlan *p;
        float ox = 0.0f, oz = 0.0f, ix = 0.0f, iz = 0.0f;
        bool home;

        if (!vill_is(c) || !world_chunk(w, block_to_chunk((int)floorf(c->x)), block_to_chunk((int)floorf(c->z))))
            continue;
        if (k == trading) { /* stands, facing the player */
            vill_face(c, px, pz);
            continue;
        }
        p = vill_plan_at(w->seed, c->x, c->z);
        home = p != NULL && vill_home(p, c->owner, &ox, &oz, &ix, &iz);
        if (is_night && home)
            night(c, ox, oz, ix, iz);
        else
            day(c, p, home, ox, oz, ix, iz);
    }
}

void vill_face(Creature *c, float px, float pz)
{
    stop(c);
    c->yaw = c->aim = atan2f(pz - c->z, px - c->x);
}

bool vill_can_trade(const Creatures *cs, int i, float px, float pz)
{
    const Creature *c;

    if (i < 0 || i >= CREATURE_MAX)
        return false;
    c = &cs->c[i];
    return vill_is(c) && dist(c, px, pz) <= VILL_TRADE_REACH;
}
