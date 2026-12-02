#include "srv.h"

#include <string.h>

#include "bed.h"
#include "block.h"
#include "creature_squid.h"
#include "pet.h"
#include "trade.h"
#include "vill.h"

/* mp-: squid, pets and villagers on a server (srv.h). They are made round
 * every player, as round the one player of a game alone, but a wild one
 * goes only when it is far from every player. A tamed pet's owner is the
 * player's number in the server's list of players seen (kept in world.dat,
 * so it is the same each time he joins; the first PET_OWNERS players may
 * have pets). Each player's pets follow him and go for what hit him; an
 * owner away, his sitting ones stay sat. A villager a player trades with
 * stands facing him. Taming and trading are asked (NET_C_USE, NET_C_TRADE)
 * and done here, against what the player holds as the server has it. */

int srv_owner(Server *s, const SrvConn *c)
{
    SrvSeen *p = srv_seen(s, c->hello.id, true); /* the same index for ever */

    return p ? (int)(p - s->seen) : -1;
}

uint8_t srv_mob_flags(const Creature *k, int me, int *count)
{
    uint8_t f = (uint8_t)((k->walking ? NET_T_WALK : 0) | (k->hurt > 0.0f ? NET_T_HURT : 0) |
                          (k->afloat ? NET_T_AFLOAT : 0));

    *count = 0;
    if (pet_kind(k->kind) && pet_tamed(k)) {
        f |= (uint8_t)(NET_T_TAMED | (pet_sitting(k) ? NET_T_SIT : 0) | (k->owner == me ? NET_T_MINE : 0));
        *count = k->collar & 15;
    } else if (vill_is(k)) {
        *count = k->collar & 15; /* its job */
    }
    return f;
}

static bool near_any(const SrvDim *d, float x, float z, float far)
{
    int i;

    for (i = 0; i < NET_SLOTS; i++) {
        const SrvConn *c = d->s->player[i];

        if (srv_in(c, d) && (c->x - x) * (c->x - x) + (c->z - z) * (c->z - z) <= far * far)
            return true;
    }
    return false;
}

void srv_mobs_step(SrvDim *d, float dt)
{
    Server *s = d->s;
    Creatures *cs = &d->cs;
    bool online[PET_OWNERS];
    int i, k;

    memset(online, 0, sizeof online);
    for (k = 0; k < CREATURE_MAX; k++) { /* far from every player: gone */
        Creature *m = &cs->c[k];

        if (m->live && ((m->kind == CREATURE_SQUID && !near_any(d, m->x, m->z, CREATURE_SQUID_FAR)) ||
                        (pet_kind(m->kind) && !pet_tamed(m) && !near_any(d, m->x, m->z, PET_FAR))))
            m->live = false;
    }
    for (i = 0; i < NET_SLOTS; i++) {
        SrvConn *c = s->player[i];
        int o;

        if (!srv_in(c, d))
            continue;
        creature_squids_near(cs, &d->world, c->x, c->z);
        pets_near(cs, &d->world, c->x, c->z);
        vills_keep(cs, &d->world, c->x, c->z);
        o = srv_owner(s, c);
        if (o >= 0 && o < PET_OWNERS) {
            online[o] = true;
            cs->owner_foe = (int16_t)c->foe;
            pets_step(cs, &d->world, o, c->x, c->y, c->z, (c->st.flags & NET_F_GROUND) != 0, dt);
        }
        c->foe = 0;
    }
    for (k = 0; k < CREATURE_MAX; k++) { /* an owner away: his sitting ones stay sat */
        Creature *m = &cs->c[k];

        if (m->live && pet_sitting(m) && (m->owner >= PET_OWNERS || !online[m->owner])) {
            m->walking = false;
            m->speed = m->vx = m->vz = 0.0f;
            m->think = 1.0f;
        }
    }
    cs->owner_foe = 0;
    vills_step(cs, &d->world, bed_night(s->daytime), -1, 0.0f, 0.0f, dt);
    for (i = 0; i < NET_SLOTS; i++) {
        SrvConn *c = s->player[i];

        if (!srv_in(c, d) || !c->trading)
            continue;
        if (c->dead || !vill_can_trade(cs, c->trading - 1, c->x, c->z))
            c->trading = 0; /* walked off, or it is gone */
        else
            vill_face(&cs->c[c->trading - 1], c->x, c->z);
    }
}

static bool reach(const SrvConn *c, const Creature *k)
{
    float dx = k->x - c->x, dy = k->y + 0.5f - (c->y + 1.6f), dz = k->z - c->z;

    return dx * dx + dy * dy + dz * dz <= (SRV_REACH + 1.0f) * (SRV_REACH + 1.0f);
}

static int has(const SrvConn *c, int id)
{
    int i, n = 0;

    for (i = 0; i < NET_INV_SLOTS; i++)
        n += c->inv[i].id == id ? c->inv[i].count : 0;
    return n;
}

static void spend(SrvConn *c, int id)
{
    int i;

    for (i = 0; i < NET_INV_SLOTS; i++)
        if (c->inv[i].id == id && c->inv[i].count > 0) {
            if (--c->inv[i].count == 0)
                c->inv[i].id = 0;
            return;
        }
}

static void reply(SrvConn *c, int type, const NetMob *m)
{
    NetW w;

    if (srv_send_begin(c, &w)) {
        net_put_mob(&w, type, m);
        srv_send_end(c, &w);
    }
}

/* L on a pet (a bone or fish only if he has one) or a villager (trading). */
static void use(Server *s, SrvConn *c, const NetMob *m)
{
    NetMob r = *m;
    Creature *k;
    int owner;

    if (m->creature >= CREATURE_MAX) {
        c->trading = 0; /* NET_MOB_NONE: done trading */
        return;
    }
    k = &srv_dim(s, c)->cs.c[m->creature];
    if (c->dead || c->tokens < 1.0f || !k->live || !reach(c, k))
        return;
    c->tokens -= 1.0f;
    if (vill_is(k)) {
        if (k->collar >= VILL_JOBS) /* no work block, no trades */
            return;
        c->trading = m->creature + 1;
        vill_face(k, c->x, c->z);
        return;
    }
    owner = srv_owner(s, c);
    r.result = PET_USE_NONE;
    if (m->held == BLOCK_AIR || has(c, m->held) > 0) {
        r.result = (uint8_t)pet_use(k, m->held, owner);
        if ((r.result == PET_USE_FAILED || r.result == PET_USE_TAMED) && s->cfg.rules.mode == GAMEMODE_SURVIVAL)
            spend(c, m->held);
    }
    reply(c, NET_S_PET, &r);
}

/* An offer of the villager he trades with, made on his bag as the server has it. */
static void trade(Server *s, SrvConn *c, const NetMob *m)
{
    NetMob r = *m;
    const TradeOffer *o;
    Hotbar hb;
    Bag bag;
    int n, i;

    if (c->dead || c->tokens < 1.0f || m->creature >= CREATURE_MAX || c->trading != m->creature + 1 ||
        !vill_can_trade(&srv_dim(s, c)->cs, m->creature, c->x, c->z))
        return;
    r.job = (uint8_t)(srv_dim(s, c)->cs.c[m->creature].collar & 15);
    o = trade_offers(r.job, &n);
    if (m->offer >= n)
        return;
    c->tokens -= 1.0f;
    memset(&hb, 0, sizeof hb);
    bag_init(&bag);
    for (i = 0; i < NET_INV_SLOTS; i++) {
        int *id = i < HOTBAR_SLOTS ? &hb.block[i] : &bag.block[i - HOTBAR_SLOTS];
        int *count = i < HOTBAR_SLOTS ? &hb.count[i] : &bag.count[i - HOTBAR_SLOTS];

        *id = c->inv[i].count ? c->inv[i].id : BLOCK_AIR;
        *count = *id ? c->inv[i].count : 0;
    }
    r.result = (uint8_t)trade_make(&hb, &bag, s->cfg.rules.mode == GAMEMODE_CREATIVE, &o[m->offer]);
    if (r.result == TRADE_DONE)
        for (i = 0; i < NET_INV_SLOTS; i++) {
            int id = i < HOTBAR_SLOTS ? hb.block[i] : bag.block[i - HOTBAR_SLOTS];
            int count = i < HOTBAR_SLOTS ? hb.count[i] : bag.count[i - HOTBAR_SLOTS];

            c->inv[i].id = (uint16_t)(count > 0 && id > 0 && id <= NET_ITEM_MAX ? id : 0);
            c->inv[i].count = (uint16_t)(c->inv[i].id ? (count > NET_COUNT_MAX ? NET_COUNT_MAX : count) : 0);
        }
    reply(c, NET_S_TRADED, &r);
}

bool srv_mob(Server *s, SrvConn *c, const uint8_t *p, int n)
{
    NetMob m;

    if ((p[0] != NET_C_USE && p[0] != NET_C_TRADE) || !net_get_mob(p, n, p[0], &m))
        return false;
    if (p[0] == NET_C_USE)
        use(s, c, &m);
    else
        trade(s, c, &m);
    return true;
}
