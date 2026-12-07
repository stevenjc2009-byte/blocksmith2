#include "srv.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "block.h"
#include "furnace.h"
#include "hopper.h"
#include "knock.h"
#include "shape_world.h"
#include "sky.h"
#include "under.h"
#include "world_coords.h"
#include "worldgen.h"

/* mp-: the server's world runs (srv.h): the chunks round each player are
 * loaded (made from the seed, then the edits put on), and there water
 * flows, crops grow, furnaces cook, drops fall and creatures walk. Every
 * block that changes, whoever changed it, is kept as an edit and goes out
 * to the players near it. und-: each of the server's two worlds (SrvDim)
 * runs this way round the players in it. */

static bool store_load(void *ctx, Chunk *c, int cx, int cz)
{
    SrvDim *d = ctx;
    SrvChunk *ch = srv_edits_find(&d->edits, cx, cz, false);

    if (!ch || ch->n == 0)
        return false; /* world_load() makes it from the seed */
    if (dim_info(d->dim)->gen != NULL) /* DIM-1: a dimension's own ground */
        dim_info(d->dim)->gen(c, d->world.seed, cx, cz);
    else
        world_gen_chunk(c, d->world.seed, cx, cz);
    srv_edits_apply(&d->edits, c, cx, cz);
    return true;
}

static bool store_save(void *ctx, const Chunk *c, int cx, int cz)
{
    (void)ctx;
    (void)c;
    (void)cx;
    (void)cz;
    return true; /* its edits were kept as they happened */
}

static void watch_set(void *ctx, const World *w, int x, int y, int z)
{
    SrvDim *d = ctx;

    if (d->flow.watch.set)
        d->flow.watch.set(d->flow.watch.ctx, w, x, y, z);
    srv_record(d, x, y, z, world_get(w, x, y, z), world_shape_state(w, x, y, z));
}

static void watch_load(void *ctx, const World *w, int cx, int cz)
{
    SrvDim *d = ctx;

    if (d->flow.watch.load)
        d->flow.watch.load(d->flow.watch.ctx, w, cx, cz);
}

void srv_sim_attach(SrvDim *d)
{
    water_flow_attach(&d->flow, &d->world); /* fills d->flow.watch */
    d->watch.set = watch_set;
    d->watch.load = watch_load;
    d->watch.ctx = d;
    world_set_watch(&d->world, &d->watch);
    circuit_attach(&d->circ, &d->world); /* circ-: told before watch, so its changes are recorded */
    d->store.load = store_load;
    d->store.save = store_save;
    d->store.ctx = d;
    world_set_store(&d->world, &d->store);
}

void srv_record(SrvDim *in, int x, int y, int z, int block, int state)
{
    Server *s = in->s;
    SrvDirty *d;

    if (!srv_edits_put(&in->edits, x, y, z, block, state))
        return;
    if (s->dirty_n >= SRV_DIRTY_MAX)
        srv_flush_dirty(s);
    d = &s->dirty[s->dirty_n++];
    d->cx = block_to_chunk(x);
    d->cz = block_to_chunk(z);
    d->e.cell = (uint16_t)net_cell(block_to_local(x), y, block_to_local(z));
    d->e.block = (uint8_t)block;
    d->e.state = (uint8_t)state;
    d->from = (int8_t)s->dirty_from;
    d->dim = (int8_t)in->dim;
}

static int pcx(const SrvConn *c)
{
    return block_to_chunk((int)floorf(c->x));
}

static int pcz(const SrvConn *c)
{
    return block_to_chunk((int)floorf(c->z));
}

static bool wanted(const SrvDim *d, int cx, int cz)
{
    int i;

    for (i = 0; i < NET_SLOTS; i++) {
        const SrvConn *c = d->s->player[i];

        if (srv_in(c, d) && abs(cx - pcx(c)) <= SRV_SIM && abs(cz - pcz(c)) <= SRV_SIM)
            return true;
    }
    return false;
}

/* Chunks no player is near go; the ones round each player come, unless
 * another wanted chunk holds their slot (two players WORLD_SLOTS chunks
 * apart: the later one's edge waits). */
void srv_sim_load(SrvDim *d)
{
    int i, j, cx, cz;

    for (j = 0; j < WORLD_SLOTS; j++)
        for (i = 0; i < WORLD_SLOTS; i++) {
            const WorldSlot *sl = &d->world.slots[j][i];

            if (sl->loaded && !wanted(d, sl->cx, sl->cz))
                world_unload(&d->world, sl->cx, sl->cz);
        }
    for (i = 0; i < NET_SLOTS; i++) {
        const SrvConn *c = d->s->player[i];

        if (!srv_in(c, d))
            continue;
        for (cz = pcz(c) - SRV_SIM; cz <= pcz(c) + SRV_SIM; cz++)
            for (cx = pcx(c) - SRV_SIM; cx <= pcx(c) + SRV_SIM; cx++)
                if (!d->world.slots[world_slot(cz)][world_slot(cx)].loaded)
                    world_load(&d->world, cx, cz);
    }
}

int srv_spawn_y(Server *s, int x, int z)
{
    World *w = &s->dim[UNDER_OVER].world;
    int cx = block_to_chunk(x), cz = block_to_chunk(z), y;

    if (!world_chunk(w, cx, cz))
        world_load(w, cx, cz);
    if (!world_chunk(w, cx, cz))
        return 100;
    for (y = 127; y > 0 && !block_solid(world_get(w, x, y, z)); y--)
        ;
    return y + 1;
}

static float flat2(float ax, float az, float bx, float bz)
{
    return (ax - bx) * (ax - bx) + (az - bz) * (az - bz);
}

static int nearest(const SrvDim *in, float x, float z, float y, bool alive)
{
    int i, best = -1;
    float bd = 0.0f;

    for (i = 0; i < NET_SLOTS; i++) {
        const SrvConn *c = in->s->player[i];
        float d;

        if (!srv_in(c, in) || (alive && c->dead))
            continue;
        d = flat2(c->x, c->z, x, z) + (c->y - y) * (c->y - y);
        if (best < 0 || d < bd) {
            best = i;
            bd = d;
        }
    }
    return best;
}

/* Monsters come, chase and go round one player at a time: the others'
 * monsters are put aside while it has its turn, so its MONSTER_MAX and
 * MONSTER_GONE count only its own. */
static void monsters(SrvDim *in, SrvConn *c, float light, float dt)
{
    Server *s = in->s;
    Creatures *cs = &in->cs;
    int i, hidden = 0, damage, foe;
    float fx = 0.0f, fz = 0.0f;

    for (i = 0; i < CREATURE_MAX && hidden < SRV_HIDE_MAX; i++) {
        Creature *k = &cs->c[i];

        if (k->live && monster_is(k->kind) && nearest(in, k->x, k->z, k->y, false) != c->slot) {
            s->hide[hidden] = *k;
            s->hide_at[hidden++] = i;
            k->live = false;
        }
    }
    monsters_step(&c->mon, cs, &in->world, &s->cfg.rules, c->x, c->y, c->z, light, dt);
    cs->owner_foe = 0;
    damage = monsters_hunt(cs, &s->cfg.rules, !c->dead, c->x, c->y, c->z, dt);
    foe = cs->owner_foe; /* mp-: the one that hit c, for which way c is knocked */
    if (foe > 0) {
        fx = cs->c[foe - 1].x;
        fz = cs->c[foe - 1].z;
        c->foe = foe; /* its wolves go for it (srv_mob.c) */
    }
    cs->owner_foe = 0;
    for (i = 0; i < hidden; i++) {
        Creature *k = &cs->c[s->hide_at[i]];

        if (k->live) { /* a new one took its place: it moves to a free one */
            int j;

            for (j = 0; j < CREATURE_MAX; j++)
                if (!cs->c[j].live) {
                    int h;
                    bool kept = false;

                    for (h = i + 1; h < hidden && !kept; h++)
                        kept = s->hide_at[h] == j;
                    if (!kept)
                        break;
                }
            if (j < CREATURE_MAX)
                cs->c[j] = *k;
        }
        *k = s->hide[i];
    }
    if (damage > 0 && s->cfg.rules.mode == GAMEMODE_SURVIVAL) {
        NetHurt h = {(uint8_t)(damage > 255 ? 255 : damage), 0, 0};
        NetW w;

        if (foe > 0)
            knock_from(fx, fz, c->x, c->z, &h.kx, &h.kz);

        if (srv_send_begin(c, &w)) {
            net_put_hurt(&w, &h);
            srv_send_end(c, &w);
        }
    }
}

/* Drops a player stands by go into its hands. */
static void pickups(SrvDim *in)
{
    int i;

    for (i = 0; i < DROPPED_MAX; i++) {
        DroppedItem *d = &in->drops.d[i];
        int who;
        SrvConn *c;

        if (!d->live || d->age < DROPPED_PICKUP_AFTER)
            continue;
        who = nearest(in, d->x, d->z, d->y, true);
        c = who >= 0 ? in->s->player[who] : NULL;
        if (!c || flat2(c->x, c->z, d->x, d->z) > DROPPED_REACH * DROPPED_REACH || d->y < c->y - 1.0f ||
            d->y > c->y + 2.0f)
            continue;
        {
            NetSlot give = {(uint16_t)d->id, (uint16_t)d->count};
            NetW w;

            if (net_slot_ok(&give) && give.id && srv_send_begin(c, &w)) {
                net_put_give(&w, &give);
                srv_send_end(c, &w);
            }
        }
        d->live = false;
    }
}

/* und-: one world's step, if a player is in it. */
static void dim_step(SrvDim *d, float light, float dt)
{
    Server *s = d->s;
    int i, at[3], in = 0;

    for (i = 0; i < NET_SLOTS; i++)
        in += srv_in(s->player[i], d);
    if (in == 0)
        return;
    srv_sim_load(d);
    furnace_tick(&d->world, (int)(dt * 1000.0f + 0.5f));
    hopper_tick(&d->world, (int)(dt * 1000.0f + 0.5f)); /* BUILD-6 */
    dropped_step(&d->drops, &d->world, dt);
    pickups(d);
    creatures_watch(&d->cs, &d->world);
    for (i = 0; i < NET_SLOTS; i++) {
        SrvConn *c = s->player[i];

        if (!srv_in(c, d))
            continue;
        monsters(d, c, light, dt);
        c->farm.rain = s->weather.raining;
        farm_grow(&c->farm, &d->world, pcx(c), pcz(c), dt, at);
    }
    srv_mobs_step(d, dt); /* mp-: squid, pets, villagers round every player */
    creatures_think(&d->cs, &d->world, dt);
    creatures_step(&d->cs, &d->world, dt);
    water_flow_update(&d->flow, &d->world, dt);
    circuit_update(&d->circ, &d->world, dt); /* circ- */
    circuit_fired_drops(&d->circ, &d->drops); /* BUILD-6: what droppers threw out */
}

void srv_sim_step(Server *s, float dt)
{
    SkyLook look;
    int i;

    s->daytime = sky_advance(s->daytime, mech_time(dt)); /* MECH-27 */
    mech_weather(&s->weather, dt);
    if (srv_players(s) == 0)
        return;
    sky_look(s->daytime, &look);
    for (i = 0; i < NET_SLOTS; i++) {
        SrvConn *c = s->player[i];

        if (!c)
            continue;
        c->tokens += SRV_EDIT_RATE * dt;
        if (c->tokens > SRV_EDIT_BURST)
            c->tokens = SRV_EDIT_BURST;
    }
    for (i = 0; i < DIM_COUNT; i++) /* DIM-1 */
        dim_step(&s->dim[i], look.light, dt);
    srv_under_step(s, dt); /* und-: a player long enough in a lit rift goes across */
}
