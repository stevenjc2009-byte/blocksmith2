#include <math.h>
#include <string.h>

#include "game_net.h"
#include "light.h"
#include "netmobs.h"
#include "world_coords.h"

/* Row 9-15: the server's animals and drops copied into survive.c's each
 * frame (game_net.h), where netclient draws them now. Their light is
 * worked out here, as creature.c and dropped.c do in the steps that do
 * not run on a server. Pure C, so the PC tests run it. */

#define LIGHTS_A_FRAME 4 /* things whose light is worked out again a frame */
#define HURT_FLASH 0.1f  /* seconds of red flash kept up while the server says hurt */

static int s_lit_next[2]; /* where the next light pass starts: animals, drops */

static int cell(float v)
{
    return (int)floorf(v);
}

/* A thing's torch light, worked out again when it went stale (as
 * creature.c and dropped.c do in their steps, which do not run here). */
static bool relight(const World *w, float x, float y, float z, float *t, int at[3], unsigned *edits,
                    float *age, float refresh)
{
    if (*age < refresh && *edits == w->torch_edits && at[0] == cell(x) && at[1] == cell(y) &&
        at[2] == cell(z))
        return false;
    if (!world_chunk(w, block_to_chunk(cell(x)), block_to_chunk(cell(z))))
        return false;
    at[0] = cell(x);
    at[1] = cell(y);
    at[2] = cell(z);
    *t = light_world_t(w, at[0], at[1], at[2]);
    *edits = w->torch_edits;
    *age = 0.0f;
    return true;
}

/* The server's animals into survive.c's, slot for slot, where netclient
 * draws them now (eased between its updates). */
static void mirror_animals(const NetClient *nc, const World *w, Creatures *cs, float dt, int *lights)
{
    int i;

    for (i = 0; i < CREATURE_MAX && i < NETC_CREATURES; i++) {
        const NetThing *t = &nc->creature[i];
        Creature *c = &cs->c[i];
        NetPose at;

        if (!t->live || t->kind >= CREATURE_KINDS || !netclient_thing_pose(nc, t, &at)) {
            c->live = false;
            continue;
        }
        if (!c->live || c->kind != t->kind) {
            memset(c, 0, sizeof *c);
            c->live = true;
            c->kind = t->kind;
            c->t = -1.0f; /* not worked out yet */
            c->lit_age = CREATURE_LIGHT_REFRESH;
        }
        c->x = at.x;
        c->y = at.y;
        c->z = at.z;
        c->yaw = at.yaw;
        c->walking = (t->flags & NET_T_WALK) != 0;
        c->hurt = (t->flags & NET_T_HURT) ? HURT_FLASH : 0.0f;
        c->afloat = (t->flags & NET_T_AFLOAT) != 0;
        c->pet = (uint8_t)(((t->flags & NET_T_TAMED) ? CREATURE_PET_TAMED : 0) | /* mp-: a pet's, a villager's */
                           ((t->flags & NET_T_SIT) ? CREATURE_PET_SITTING : 0));
        c->collar = (uint8_t)(t->count & 15);
        c->owner = (t->flags & NET_T_MINE) ? NETMOBS_ME : NETMOBS_OTHER;
        c->lit_age += dt;
    }
    for (i = 0; i < CREATURE_MAX && *lights < LIGHTS_A_FRAME; i++) { /* round, so none waits */
        int k = (s_lit_next[0] + i) % CREATURE_MAX;
        Creature *c = &cs->c[k];

        if (c->live && relight(w, c->x, c->y, c->z, &c->t, c->lit_at, &c->lit_edits, &c->lit_age,
                               CREATURE_LIGHT_REFRESH)) {
            (*lights)++;
            s_lit_next[0] = (k + 1) % CREATURE_MAX;
        }
    }
}

/* The server's drops into survive.c's, slot for slot. */
static void mirror_drops(const NetClient *nc, const World *w, Dropped *d, float dt, int *lights)
{
    int i;

    for (i = 0; i < DROPPED_MAX && i < NETC_DROPS; i++) {
        const NetThing *t = &nc->drop[i];
        DroppedItem *p = &d->d[i];
        NetSlot s = {t->kind, t->count};
        NetPose at;

        if (!t->live || s.id == 0 || !net_slot_ok(&s) || !netclient_thing_pose(nc, t, &at)) {
            p->live = false;
            continue;
        }
        if (!p->live || p->id != t->kind) {
            memset(p, 0, sizeof *p);
            p->live = true;
            p->id = t->kind;
            p->t = -1.0f;
            p->lit_age = DROPPED_LIGHT_REFRESH;
        }
        p->count = t->count;
        p->x = at.x;
        p->y = at.y;
        p->z = at.z;
        p->age += dt;
        p->lit_age += dt;
    }
    for (i = 0; i < DROPPED_MAX && *lights < LIGHTS_A_FRAME; i++) {
        int k = (s_lit_next[1] + i) % DROPPED_MAX;
        DroppedItem *p = &d->d[k];

        if (p->live && relight(w, p->x, p->y, p->z, &p->t, p->lit_at, &p->lit_edits, &p->lit_age,
                               DROPPED_LIGHT_REFRESH)) {
            (*lights)++;
            s_lit_next[1] = (k + 1) % DROPPED_MAX;
        }
    }
}

void game_net_mirror(const NetClient *nc, const World *w, Creatures *cs, Dropped *d, float dt)
{
    int lights = 0;

    mirror_animals(nc, w, cs, dt, &lights);
    mirror_drops(nc, w, d, dt, &lights);
}
