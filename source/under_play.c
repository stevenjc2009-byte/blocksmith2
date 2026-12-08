#include "under_play.h"

#include <math.h>

#include "box.h"
#include "creature.h"
#include "dropped.h"
#include "meshes.h"
#include "ride.h"
#include "savebg.h"
#include "sign.h"
#include "survive_ride.h"
#include "survive_world.h"
#include "under.h"
#include "under_link.h"
#include "world_coords.h"

/* The rift in play (under_play.h). */

#define UNDER_VIEW 2 /* the stream's view at the far rift (stream_view() makes it 2 at least) */

static UnderTimer s_timer;
static bool s_timed;

/* To dimension dim's world: the one left packed (written on the save thread), every chunk put away, the other's
 * store and files, and what moves with the world (drops, water, meshes)
 * started again. False only if the underworld's folder would not open. */
static bool swap(const SurviveParts *sp, WaterFlow *flow, Circuits *circ, int dim)
{
    World *w = sp->world;
    SaveWorld *sw = under_save();
    int from = w->dim; /* DIM-5: whose drops wait */

    if (sw != NULL)
        savebg_leave(w, survive_animals(), sw);
    survive_ride_respawn(); /* off any ride: rides stay in their world */
    if (!under_switch(w, sw, dim))
        return false;
    if (sw != NULL) {
        savebg_rebind(w, survive_animals(), sw);
    } else {
        box_init(&w->boxes);
        sign_init(&w->signs);
        creatures_init(survive_animals());
        rides_init(survive_rides());
    }
    if (flow != NULL) { /* bugs-1: each world's drops wait while the player is in the other */
        survive_world_move_drops(from, dim);
    } else { /* a server's drops are its own (the mirror) */
        int k;

        dropped_init(survive_drops());
        for (k = 0; k < DIM_COUNT; k++)
            dropped_init(&g_survive_world.parked[k]);
    }
    if (flow != NULL) { /* und-: none on a server (it runs them) */
        water_flow_init(flow);
        water_flow_attach(flow, w);
        circuit_attach(circ, w); /* circ-: after the water, as game.c */
    }
    meshes_free();
    return true;
}

bool under_step(const SurviveParts *sp, WaterFlow *flow, Circuits *circ, float dt)
{
    Player *p = sp->player;
    UnderGate from;
    float pos[3];

    survive_step(sp, dt);
    if (!s_timed) {
        under_timer_init(&s_timer);
        s_timer.armed = false; /* loaded standing in a rift: step out first */
        s_timed = true;
    }
    if (!under_timer_step(&s_timer, sp->survival->health > 0 && under_in_rift(sp->world, p->x, p->y, p->z),
                          dt))
        return false;
    if (!under_gate_at(sp->world, p->x, p->y, p->z, &from)) { /* its frame broken: it went out */
        meshes_rebuild_around(sp->world, (int)floorf(p->x), (int)floorf(p->y) + 1, (int)floorf(p->z));
        return false;
    }
    if (!swap(sp, flow, circ, under_gate_to(sp->world, &from))) /* DIM-2: the keystone's */
        return false;
    under_arrive(sp->world, &from, pos);
    p->x = pos[0];
    p->y = pos[1];
    p->z = pos[2];
    p->vy = 0.0f;
    sp->survival->top = pos[1]; /* no fall from the height left */
    meshes_stream(sp->world, block_to_chunk((int)floorf(pos[0])), block_to_chunk((int)floorf(pos[2])), UNDER_VIEW,
                  UNDER_ARRIVE_JOBS);
    return true;
}

bool under_respawn(const SurviveParts *sp, WaterFlow *flow, Circuits *circ, int view)
{
    if (sp->world->dim != DIM_HOME) {
        survive_spill(sp); /* bugs-1: the death's drops lie where it happened, below */
        swap(sp, flow, circ, DIM_HOME);
    }
    return survive_respawn_spilled(sp, view);
}

bool under_net_cross(const SurviveParts *sp, int dim, const float pos[3])
{
    Player *p = sp->player;

    if (sp->world->dim != dim && !swap(sp, NULL, NULL, dim))
        return false;
    p->x = pos[0];
    p->y = pos[1];
    p->z = pos[2];
    p->vy = 0.0f;
    sp->survival->top = pos[1];
    return meshes_stream(sp->world, block_to_chunk((int)floorf(pos[0])), block_to_chunk((int)floorf(pos[2])),
                         UNDER_VIEW, UNDER_ARRIVE_JOBS);
}
