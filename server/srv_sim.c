#include "srv.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "block.h"
#include "creature_squid.h"
#include "furnace.h"
#include "knock.h"
#include "shape_world.h"
#include "sky.h"
#include "world_coords.h"
#include "worldgen.h"

/* mp-: the server's world runs (srv.h): the chunks round each player are
 * loaded (made from the seed, then the edits put on), and there water
 * flows, crops grow, furnaces cook, drops fall and creatures walk. Every
 * block that changes, whoever changed it, is kept as an edit and goes out
 * to the players near it. */

static bool store_load(void *ctx, Chunk *c, int cx, int cz)
{
    Server *s = ctx;
    SrvChunk *ch = srv_edits_find(&s->edits, cx, cz, false);

    if (!ch || ch->n == 0)
        return false; /* world_load() makes it from the seed */
    world_gen_chunk(c, s->world.seed, cx, cz);
    srv_edits_apply(&s->edits, c, cx, cz);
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
    Server *s = ctx;

    if (s->flow.watch.set)
        s->flow.watch.set(s->flow.watch.ctx, w, x, y, z);
    srv_record(s, x, y, z, world_get(w, x, y, z), world_shape_state(w, x, y, z));
}

static void watch_load(void *ctx, const World *w, int cx, int cz)
{
    Server *s = ctx;

    if (s->flow.watch.load)
        s->flow.watch.load(s->flow.watch.ctx, w, cx, cz);
}

void srv_sim_attach(Server *s)
{
    water_flow_attach(&s->flow, &s->world); /* fills s->flow.watch */
    s->watch.set = watch_set;
    s->watch.load = watch_load;
    s->watch.ctx = s;
    world_set_watch(&s->world, &s->watch);
    circuit_attach(&s->circ, &s->world); /* circ-: told before watch, so its changes are recorded */
    s->store.load = store_load;
    s->store.save = store_save;
    s->store.ctx = s;
    world_set_store(&s->world, &s->store);
}

void srv_record(Server *s, int x, int y, int z, int block, int state)
{
    SrvDirty *d;

    if (!srv_edits_put(&s->edits, x, y, z, block, state))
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
}

static int pcx(const SrvConn *c)
{
    return block_to_chunk((int)floorf(c->x));
}

static int pcz(const SrvConn *c)
{
    return block_to_chunk((int)floorf(c->z));
}

static bool wanted(const Server *s, int cx, int cz)
{
    int i;

    for (i = 0; i < NET_SLOTS; i++) {
        const SrvConn *c = s->player[i];

        if (c && abs(cx - pcx(c)) <= SRV_SIM && abs(cz - pcz(c)) <= SRV_SIM)
            return true;
    }
    return false;
}

/* Chunks no player is near go; the ones round each player come, unless
 * another wanted chunk holds their slot (two players WORLD_SLOTS chunks
 * apart: the later one's edge waits). */
void srv_sim_load(Server *s)
{
    int i, j, cx, cz;

    for (j = 0; j < WORLD_SLOTS; j++)
        for (i = 0; i < WORLD_SLOTS; i++) {
            const WorldSlot *sl = &s->world.slots[j][i];

            if (sl->loaded && !wanted(s, sl->cx, sl->cz))
                world_unload(&s->world, sl->cx, sl->cz);
        }
    for (i = 0; i < NET_SLOTS; i++) {
        const SrvConn *c = s->player[i];

        if (!c)
            continue;
        for (cz = pcz(c) - SRV_SIM; cz <= pcz(c) + SRV_SIM; cz++)
            for (cx = pcx(c) - SRV_SIM; cx <= pcx(c) + SRV_SIM; cx++)
                if (!s->world.slots[world_slot(cz)][world_slot(cx)].loaded)
                    world_load(&s->world, cx, cz);
    }
}

int srv_spawn_y(Server *s, int x, int z)
{
    int cx = block_to_chunk(x), cz = block_to_chunk(z), y;

    if (!world_chunk(&s->world, cx, cz))
        world_load(&s->world, cx, cz);
    if (!world_chunk(&s->world, cx, cz))
        return 100;
    for (y = 127; y > 0 && !block_solid(world_get(&s->world, x, y, z)); y--)
        ;
    return y + 1;
}

static float flat2(float ax, float az, float bx, float bz)
{
    return (ax - bx) * (ax - bx) + (az - bz) * (az - bz);
}

static int nearest(const Server *s, float x, float z, float y, bool alive)
{
    int i, best = -1;
    float bd = 0.0f;

    for (i = 0; i < NET_SLOTS; i++) {
        const SrvConn *c = s->player[i];
        float d;

        if (!c || (alive && c->dead))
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
static void monsters(Server *s, SrvConn *c, float light, float dt)
{
    int i, hidden = 0, damage, foe;
    int16_t owner_foe = s->cs.owner_foe;
    float fx = 0.0f, fz = 0.0f;

    for (i = 0; i < CREATURE_MAX && hidden < SRV_HIDE_MAX; i++) {
        Creature *k = &s->cs.c[i];

        if (k->live && monster_is(k->kind) && nearest(s, k->x, k->z, k->y, false) != c->slot) {
            s->hide[hidden] = *k;
            s->hide_at[hidden++] = i;
            k->live = false;
        }
    }
    monsters_step(&c->mon, &s->cs, &s->world, &s->cfg.rules, c->x, c->y, c->z, light, dt);
    s->cs.owner_foe = 0;
    damage = monsters_hunt(&s->cs, &s->cfg.rules, !c->dead, c->x, c->y, c->z, dt);
    foe = s->cs.owner_foe; /* mp-: the one that hit c, for which way c is knocked */
    if (foe > 0) {
        fx = s->cs.c[foe - 1].x;
        fz = s->cs.c[foe - 1].z;
    } else {
        s->cs.owner_foe = owner_foe;
    }
    for (i = 0; i < hidden; i++) {
        Creature *k = &s->cs.c[s->hide_at[i]];

        if (k->live) { /* a new one took its place: it moves to a free one */
            int j;

            for (j = 0; j < CREATURE_MAX; j++)
                if (!s->cs.c[j].live) {
                    int h;
                    bool kept = false;

                    for (h = i + 1; h < hidden && !kept; h++)
                        kept = s->hide_at[h] == j;
                    if (!kept)
                        break;
                }
            if (j < CREATURE_MAX)
                s->cs.c[j] = *k;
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
static void pickups(Server *s)
{
    int i;

    for (i = 0; i < DROPPED_MAX; i++) {
        DroppedItem *d = &s->drops.d[i];
        int who;
        SrvConn *c;

        if (!d->live || d->age < DROPPED_PICKUP_AFTER)
            continue;
        who = nearest(s, d->x, d->z, d->y, true);
        c = who >= 0 ? s->player[who] : NULL;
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

void srv_sim_step(Server *s, float dt)
{
    SkyLook look;
    int i, at[3];

    s->daytime = sky_advance(s->daytime, dt);
    weather_step(&s->weather, dt);
    if (srv_players(s) == 0)
        return;
    srv_sim_load(s);
    furnace_tick(&s->world, (int)(dt * 1000.0f + 0.5f));
    dropped_step(&s->drops, &s->world, dt);
    pickups(s);
    creatures_watch(&s->cs, &s->world);
    sky_look(s->daytime, &look);
    for (i = 0; i < NET_SLOTS; i++) {
        SrvConn *c = s->player[i];

        if (!c)
            continue;
        c->tokens += SRV_EDIT_RATE * dt;
        if (c->tokens > SRV_EDIT_BURST)
            c->tokens = SRV_EDIT_BURST;
        creature_squids_keep(&s->cs, &s->world, c->x, c->z);
        monsters(s, c, look.light, dt);
        farm_grow(&c->farm, &s->world, pcx(c), pcz(c), dt, at);
    }
    creatures_think(&s->cs, &s->world, dt);
    creatures_step(&s->cs, &s->world, dt);
    water_flow_update(&s->flow, &s->world, dt);
    circuit_update(&s->circ, &s->world, dt); /* circ- */
}
