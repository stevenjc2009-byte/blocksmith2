#include <math.h>
#include <string.h>

#include "game_net.h"
#include "item.h"
#include "netmobs.h"
#include "pet.h"
#include "srvbots.h"
#include "test.h"
#include "trade.h"
#include "vill.h"

/* mp-: pets and villagers on a server (srv_mob.c, netmobs.h): taming only
 * with a bone the server knows the player holds, the tamed wolf his alone
 * (sit, stand, follow), each player told which pets are his; a wild one
 * kept while any player is near; trades made by the server against what
 * the player holds, never without the emeralds. */

enum { A, B };

static NetMob s_pet[2], s_traded[2];
static int s_pets[2], s_trades[2];
static Creatures s_mirror; /* A's game's animals */
static Dropped s_drops;

static void on_event(int b, const NetEvent *ev)
{
    if (b > B)
        return;
    if (ev->type == NETC_EV_PET) {
        s_pet[b] = ev->mob;
        s_pets[b]++;
    } else if (ev->type == NETC_EV_TRADED) {
        s_traded[b] = ev->mob;
        s_trades[b]++;
    }
}

/* The message, both ways, and what is out of range refused. */
static void wire(void)
{
    static uint8_t buf[64];
    NetMob m = {300, ITEM_BONE, 3, 2, 1}, got;
    NetW w;

    netw_init(&w, buf, sizeof buf);
    CHECK_EQ_INT(net_put_mob(&w, NET_C_USE, &m), 1);
    CHECK_EQ_INT(net_get_mob(w.p + 2, w.p[0] | (w.p[1] << 8), NET_C_USE, &got), 1);
    CHECK_EQ_INT(got.creature == 300 && got.held == ITEM_BONE && got.job == 3 && got.offer == 2 && got.result == 1, 1);
    CHECK_EQ_INT(net_get_mob(w.p + 2, w.p[0] | (w.p[1] << 8), NET_C_TRADE, &got), 0); /* the type is checked */
    m.held = NET_ITEM_MAX + 1;
    netw_init(&w, buf, sizeof buf);
    CHECK_EQ_INT(net_put_mob(&w, NET_C_USE, &m), 0);
}

static SrvConn *conn(int b)
{
    return g_srv->player[g_bot[b].nc.welcome.slot];
}

static int free_slot(void)
{
    int i;

    for (i = CREATURE_MAX - 1; i > 0 && g_srv->dim[0].cs.c[i].live; i--)
        ;
    return i;
}

static int place(int kind, float x, float y, float z)
{
    int i = free_slot();
    Creature *c = &g_srv->dim[0].cs.c[i];

    memset(c, 0, sizeof *c);
    c->live = true;
    c->kind = kind;
    c->x = x;
    c->y = y;
    c->z = z;
    c->t = -1.0f;
    c->rng = 1234u + (uint32_t)i;
    c->think = 30.0f;
    return i;
}

static int held(int b, int id)
{
    const SrvConn *c = conn(b);
    int i, n = 0;

    for (i = 0; c && i < NET_INV_SLOTS; i++)
        n += c->inv[i].id == id ? c->inv[i].count : 0;
    return n;
}

static void give(int b, int bones, int emeralds)
{
    NetSlot inv[NET_INV_SLOTS];

    memset(inv, 0, sizeof inv);
    inv[0].id = bones ? ITEM_BONE : 0;
    inv[0].count = (uint16_t)bones;
    inv[1].id = emeralds ? ITEM_EMERALD : 0;
    inv[1].count = (uint16_t)emeralds;
    netclient_set_inv(&g_bot[b].nc, inv);
    bots_run(0.6);
}

static float dist(const Creature *k, int b)
{
    const SrvConn *c = conn(b);

    return sqrtf((k->x - c->x) * (k->x - c->x) + (k->z - c->z) * (k->z - c->z));
}

/* Taming, whose it is, sit and stand, following. */
static void pets(float x, float y, float z)
{
    int w = place(CREATURE_WOLF, x + 1.5f, y, z), n;
    Creature *k = &g_srv->dim[0].cs.c[w];
    const NetThing *ta = &g_bot[A].nc.creature[w], *tb = &g_bot[B].nc.creature[w];
    float before;

    bots_run(0.3);
    netclient_use(&g_bot[A].nc, w, ITEM_BONE); /* says a bone, holds none */
    bots_run(0.3);
    CHECK_EQ_INT(s_pets[A], 1);
    CHECK_EQ_INT(s_pet[A].result, PET_USE_NONE);
    CHECK_EQ_INT(pet_tamed(k), 0);

    give(A, 10, 0);
    CHECK_EQ_INT(held(A, ITEM_BONE), 10);
    for (n = 0; n < 12 && !pet_tamed(k); n++) {
        netclient_use(&g_bot[A].nc, w, ITEM_BONE);
        bots_run(0.3);
    }
    CHECK_EQ_INT(pet_tamed(k), 1);
    CHECK_EQ_INT(s_pet[A].result, PET_USE_TAMED);
    CHECK_EQ_INT(k->owner, srv_owner(g_srv, conn(A)));
    CHECK_EQ_INT(held(A, ITEM_BONE), 10 - n); /* each try spent, on the server */
    bots_run(0.3);
    CHECK_EQ_INT((ta->flags & (NET_T_TAMED | NET_T_MINE)) == (NET_T_TAMED | NET_T_MINE), 1);
    CHECK_EQ_INT(ta->count, PET_COLLAR_DEFAULT);
    CHECK_EQ_INT((tb->flags & (NET_T_TAMED | NET_T_MINE)) == NET_T_TAMED, 1); /* B is told: not his */

    game_net_mirror(&g_bot[A].nc, &g_srv->dim[0].world, &s_mirror, &s_drops, 0.03f);
    CHECK_EQ_INT(pet_tamed(&s_mirror.c[w]) && s_mirror.c[w].owner == NETMOBS_ME, 1);
    CHECK_EQ_INT(s_mirror.c[w].collar, PET_COLLAR_DEFAULT);
    CHECK_EQ_INT(netmobs_pet_use(&g_bot[A].nc, &s_mirror, BLOCK_AIR, w), 1); /* A's game asks */
    game_net_mirror(&g_bot[B].nc, &g_srv->dim[0].world, &s_mirror, &s_drops, 0.03f);
    CHECK_EQ_INT(s_mirror.c[w].owner, NETMOBS_OTHER);
    CHECK_EQ_INT(netmobs_pet_use(&g_bot[B].nc, &s_mirror, BLOCK_AIR, w), 0); /* B's does not */

    bots_run(0.3); /* A's empty hand (sent above): sat */
    CHECK_EQ_INT(pet_sitting(k), 1);
    CHECK_EQ_INT(s_pet[A].result, PET_USE_SAT);
    CHECK_EQ_INT((ta->flags & NET_T_SIT) != 0, 1);
    netclient_use(&g_bot[B].nc, w, BLOCK_AIR); /* not B's to stand up */
    bots_run(0.3);
    CHECK_EQ_INT(pet_sitting(k), 1);
    CHECK_EQ_INT(s_pet[B].result, PET_USE_NONE);
    netclient_use(&g_bot[A].nc, w, BLOCK_AIR);
    bots_run(0.3);
    CHECK_EQ_INT(pet_sitting(k), 0);
    CHECK_EQ_INT(s_pet[A].result, PET_USE_STOOD);

    bots_move(A, x + 9.5f, y, z); /* A walks off: it follows */
    bots_run(0.3);
    before = dist(k, A);
    bots_run(5.0);
    CHECK_EQ_INT(dist(k, A) < before - 2.0f, 1);
    bots_move(A, x, y, z);
    bots_run(0.5);
}

/* A grower: no emeralds, no bread; with them, the trade made on the server. */
static void trades(float x, float y, float z)
{
    Creature *v = NULL;
    int i, d;

    for (d = 2; d < 6 && !v; d++)
        v = vill_make(&g_srv->dim[0].cs, &g_srv->dim[0].world, (int)floorf(x) - d, (int)floorf(z), VILL_GROWER, 0, 99u);
    CHECK_EQ_INT(v != NULL, 1);
    if (!v)
        return;
    i = (int)(v - g_srv->dim[0].cs.c);
    v->think = 30.0f;
    world_set(&g_srv->dim[0].world, (int)floorf(v->x) - 1, (int)floorf(v->y), (int)floorf(v->z), BLOCK_HAY_BALE); /* its job: a grower's work block */
    bots_run(1.2);
    CHECK_EQ_INT(v->collar, VILL_GROWER);
    netclient_trade(&g_bot[A].nc, i, 1); /* not trading with it: nothing */
    bots_run(0.3);
    CHECK_EQ_INT(s_trades[A], 0);
    netclient_use(&g_bot[A].nc, i, BLOCK_AIR);
    bots_run(0.3);
    CHECK_EQ_INT(conn(A)->trading, i + 1);
    CHECK_EQ_INT(v->walking, 0); /* stands, facing A */

    give(A, 0, 0);
    netclient_trade(&g_bot[A].nc, i, 1); /* 1 emerald for 6 bread, holding none */
    bots_run(0.3);
    CHECK_EQ_INT(s_trades[A], 1);
    CHECK_EQ_INT(s_traded[A].result, TRADE_SHORT);
    CHECK_EQ_INT(held(A, ITEM_BREAD), 0);

    give(A, 0, 3);
    netclient_trade(&g_bot[A].nc, i, 1);
    bots_run(0.3);
    CHECK_EQ_INT(s_trades[A], 2);
    CHECK_EQ_INT(s_traded[A].result, TRADE_DONE);
    CHECK_EQ_INT(s_traded[A].job, VILL_GROWER);
    CHECK_EQ_INT(held(A, ITEM_EMERALD), 2);
    CHECK_EQ_INT(held(A, ITEM_BREAD), 6);

    bots_move(A, x + 9.0f, y, z); /* walked off: trading ends */
    bots_run(0.5);
    CHECK_EQ_INT(conn(A)->trading, 0);
    netclient_trade(&g_bot[A].nc, i, 1);
    bots_run(0.3);
    CHECK_EQ_INT(s_trades[A], 2);
    bots_move(A, x, y, z);
    bots_run(0.5);
    /* Its work block broken: jobless, and the server will not start a trade with it. */
    world_set(&g_srv->dim[0].world, (int)floorf(v->x) - 1, (int)floorf(v->y), (int)floorf(v->z), BLOCK_AIR);
    bots_run(1.5);
    CHECK_EQ_INT(v->collar, VILL_JOBLESS);
    netclient_use(&g_bot[A].nc, i, BLOCK_AIR);
    bots_run(0.3);
    CHECK_EQ_INT(conn(A)->trading, 0);
}

static int count_of(const Hotbar *hb, const Bag *bag, int id)
{
    int s, n = 0;

    for (s = 0; s < HOTBAR_SLOTS; s++)
        n += hb->block[s] == id ? hb->count[s] : 0;
    for (s = 0; s < BAG_SLOTS; s++)
        n += bag->block[s] == id ? bag->count[s] : 0;
    return n;
}

/* The answers in the game: a bone spent, the server's trade made in the bag. */
static void answers(void)
{
    static Hotbar hb;
    static Bag bag;
    TradeUi t = {true, 7, VILL_GROWER, TRADE_UI_NONE};
    NetEvent ev;
    bool tamed = false;

    hotbar_init(&hb);
    bag_init(&bag);
    memset(&hb, 0, sizeof hb);
    hb.block[2] = ITEM_BONE;
    hb.count[2] = 2;
    hb.block[3] = ITEM_EMERALD;
    hb.count[3] = 3;
    memset(&ev, 0, sizeof ev);
    ev.type = NETC_EV_PET;
    ev.mob.creature = 5;
    ev.mob.held = ITEM_BONE;
    ev.mob.result = PET_USE_TAMED;
    CHECK_EQ_INT(netmobs_event(&ev, &hb, &bag, &t, true, &tamed), 1);
    CHECK_EQ_INT(tamed && hb.count[2] == 1, 1);
    ev.mob.result = PET_USE_SAT; /* no burst, nothing spent */
    CHECK_EQ_INT(netmobs_event(&ev, &hb, &bag, &t, true, &tamed), 0);
    CHECK_EQ_INT(hb.count[2], 1);
    ev.type = NETC_EV_TRADED;
    ev.mob.creature = 7;
    ev.mob.job = VILL_GROWER;
    ev.mob.offer = 1;
    ev.mob.result = TRADE_DONE;
    netmobs_event(&ev, &hb, &bag, &t, true, &tamed);
    CHECK_EQ_INT(hb.count[3], 2);
    CHECK_EQ_INT(count_of(&hb, &bag, ITEM_BREAD), 6);
    CHECK_EQ_INT(t.last, TRADE_DONE);
    ev.mob.result = TRADE_SHORT; /* refused: nothing changes */
    netmobs_event(&ev, &hb, &bag, &t, true, &tamed);
    CHECK_EQ_INT(hb.count[3], 2);
    CHECK_EQ_INT(t.last, TRADE_SHORT);
}

/* A wild wolf beside B stays though A is far; one far from both goes. */
static void kept(float x, float y, float z)
{
    int step, near_b, lone;

    for (step = 1; step <= 24; step++) { /* A 120 blocks east, 10 a second in a cart: the server takes it */
        bots_move_flags(A, x + 5.0f * (float)step, y, z, NET_F_RIDE);
        bots_run(0.5);
    }
    near_b = place(CREATURE_WOLF, x + 1.5f, y, z - 1.5f);
    CHECK_EQ_INT(dist(&g_srv->dim[0].cs.c[near_b], A) > PET_FAR, 1); /* A really is far */
    lone = place(CREATURE_WOLF, x - 100.0f, y, z);
    bots_run(1.0);
    CHECK_EQ_INT(g_srv->dim[0].cs.c[near_b].live && g_srv->dim[0].cs.c[near_b].kind == CREATURE_WOLF, 1);
    CHECK_EQ_INT(g_srv->dim[0].cs.c[lone].live, 0);
}

static void served(void)
{
    float x, y, z;

    memset(s_pets, 0, sizeof s_pets);
    memset(s_trades, 0, sizeof s_trades);
    g_bots_event = on_event;
    CHECK_EQ_INT(bots_server(true), 1);
    g_srv->cfg.rules.mode = GAMEMODE_SURVIVAL;
    CHECK_EQ_INT(bots_connect(A, 0x7F000051u, "owner", 51), 1);
    CHECK_EQ_INT(bots_connect(B, 0x7F000052u, "other", 52), 1);
    x = net_unfix(g_bot[A].nc.welcome.pos.x);
    y = net_unfix(g_bot[A].nc.welcome.pos.y);
    z = net_unfix(g_bot[A].nc.welcome.pos.z);
    bots_move(A, x, y, z);
    bots_move(B, x, y, z + 1.5f);
    bots_run(0.5);
    pets(x, y, z);
    trades(x, y, z);
    kept(x, y, z);
    g_bots_event = NULL;
    bots_server_stop();
}

void test_server_mobs(void)
{
    wire();
    answers();
    served();
}
