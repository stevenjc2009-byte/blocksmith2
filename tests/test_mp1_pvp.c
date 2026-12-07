#include <string.h>

#include "netclient.h"
#include "srvbots.h"
#include "test.h"
#include "test_mp.h"

/* MP-1: R on another player on a server hurts them, if the server's pvp
 * switch is on (server.cfg "pvp = on"); within reach, not too fast, both
 * alive, survival; a kill told to all. */

enum { A, B };

static int s_hurts, s_self; /* hurts to B, to A */
static NetHurt s_hurt;

static void on_event(int b, const NetEvent *ev)
{
    if (b == B && ev->type == NETC_EV_HURT) {
        s_hurts++;
        s_hurt = ev->hurt;
    }
    if (b == A && ev->type == NETC_EV_HURT)
        s_self++;
}

static void wire(void)
{
    uint8_t buf[64];
    NetW w;
    unsigned slot = 99;

    netw_init(&w, buf, sizeof buf);
    CHECK_EQ_INT(net_put_pvp(&w, 5), 1);
    CHECK_EQ_INT(net_get_pvp(buf + 2, w.n - 2, &slot), 1);
    CHECK_EQ_INT((int)slot, 5);
    netw_init(&w, buf, sizeof buf);
    net_put_pvp(&w, NET_SLOTS); /* no such slot: refused on read */
    CHECK_EQ_INT(net_get_pvp(buf + 2, w.n - 2, &slot), 0);
    CHECK_EQ_INT(net_get_pvp(buf + 2, w.n - 3, &slot), 0); /* short */
}

static void place(NetClient *nc, int slot, float x, float y, float z, uint8_t flags)
{
    NetRemote *r = &nc->remote[slot];

    r->present = r->seen = true;
    r->flags = flags;
    r->lerp.from[0] = r->lerp.to[0] = x;
    r->lerp.from[1] = r->lerp.to[1] = y;
    r->lerp.from[2] = r->lerp.to[2] = z;
    r->lerp.dur = 0.01f;
}

/* The ray against the players drawn: nearest, within reach, not the dead. */
static void ray(void)
{
    static NetClient nc;
    float d = 0.0f;

    memset(&nc, 0, sizeof nc);
    nc.now = 5.0f;
    place(&nc, 3, 2.0f, 0.0f, 0.0f, 0);
    place(&nc, 6, 3.0f, 0.0f, 0.0f, 0);
    CHECK_EQ_INT(netclient_player_ray(&nc, 0.0f, 1.6f, 0.0f, 1.0f, 0.0f, 0.0f, 5.0f, &d), 3); /* nearer, though first */
    CHECK_EQ_INT(d > 1.6f && d < 1.8f, 1); /* body is 0.6 wide */
    CHECK_EQ_INT(netclient_player_ray(&nc, 0.0f, 1.6f, 0.0f, -1.0f, 0.0f, 0.0f, 5.0f, &d), -1); /* behind */
    CHECK_EQ_INT(netclient_player_ray(&nc, 0.0f, 1.6f, 0.0f, 1.0f, 0.0f, 0.0f, 1.5f, &d), -1); /* out of reach */
    CHECK_EQ_INT(netclient_player_ray(&nc, 0.0f, 1.6f, 0.0f, 0.0f, 0.0f, 1.0f, 5.0f, &d), -1); /* aside */
    CHECK_EQ_INT(netclient_player_ray(&nc, 0.0f, 2.5f, 0.0f, 1.0f, 0.0f, 0.0f, 5.0f, &d), -1); /* over its head */
    nc.remote[3].flags = NET_F_DEAD;
    CHECK_EQ_INT(netclient_player_ray(&nc, 0.0f, 1.6f, 0.0f, 1.0f, 0.0f, 0.0f, 5.0f, &d), 6); /* the dead: through */
    nc.remote[6].seen = false;
    CHECK_EQ_INT(netclient_player_ray(&nc, 0.0f, 1.6f, 0.0f, 1.0f, 0.0f, 0.0f, 5.0f, &d), -1);
}

static void cfg(void)
{
    SrvConfig c;

    memset(&c, 0, sizeof c);
    srv_config_more(&c, "pvp", "on");
    CHECK_EQ_INT(c.pvp, 1);
    srv_config_more(&c, "pvp", "off");
    CHECK_EQ_INT(c.pvp, 0);
    srv_config_more(&c, "pvp", "yes");
    CHECK_EQ_INT(c.pvp, 1);
}

static int slot_of(const char *name)
{
    int i;

    for (i = 0; i < NET_SLOTS; i++)
        if (g_srv->player[i] && !strcmp(g_srv->player[i]->name, name))
            return i;
    return -1;
}

static void hit(int victim)
{
    netclient_pvp(&g_bot[A].nc, victim);
    bots_run(0.1);
}

/* The real server: off by default, then on. */
static void served(void)
{
    float x, y, z;
    int b;

    s_hurts = s_self = 0;
    g_bots_event = on_event;
    CHECK_EQ_INT(bots_server(true), 1);
    CHECK_EQ_INT(g_srv->ex.pvp, 0); /* off unless server.cfg says */
    g_srv->cfg.rules.mode = GAMEMODE_SURVIVAL;
    CHECK_EQ_INT(bots_connect(A, 0x7F000051u, "ALICE", 51), 1);
    CHECK_EQ_INT(bots_connect(B, 0x7F000052u, "BOB", 52), 1);
    x = net_unfix(g_bot[A].nc.welcome.pos.x);
    y = net_unfix(g_bot[A].nc.welcome.pos.y);
    z = net_unfix(g_bot[A].nc.welcome.pos.z);
    bots_move(A, x, y, z);
    bots_move(B, x + 1.5f, y, z);
    bots_run(0.5);
    b = slot_of("BOB");
    CHECK_EQ_INT(b >= 0, 1);
    if (b < 0)
        return;
    hit(b);
    CHECK_EQ_INT(s_hurts, 0); /* switched off: nothing */
    g_srv->ex.pvp = true;
    bots_run(0.5);
    hit(b);
    CHECK_EQ_INT(s_hurts, 1);
    CHECK_EQ_INT(s_hurt.damage >= 1, 1);
    CHECK_EQ_INT(s_hurt.kx > 0, 1); /* away from ALICE: to +x */
    hit(b); /* again at once: too fast */
    CHECK_EQ_INT(s_hurts, 1);
    bots_run(0.5);
    netclient_pvp(&g_bot[A].nc, slot_of("ALICE")); /* itself: nothing */
    bots_run(0.1);
    CHECK_EQ_INT(s_hurts, 1);
    CHECK_EQ_INT(s_self, 0);
    g_srv->player[b]->dim = 1; /* the other world: nothing */
    hit(b);
    CHECK_EQ_INT(s_hurts, 1);
    g_srv->player[b]->dim = 0;
    bots_run(0.5);
    g_srv->player[slot_of("ALICE")]->dead = true; /* the dead hit nothing */
    hit(b);
    CHECK_EQ_INT(s_hurts, 1);
    g_srv->player[slot_of("ALICE")]->dead = false;
    bots_run(0.5);
    g_srv->player[b]->x += 12.0f; /* out of reach (as the server has it: a move that far would be pulled back) */
    hit(b);
    CHECK_EQ_INT(s_hurts, 1);
    g_srv->player[b]->x -= 12.0f;
    bots_run(0.5);
    g_srv->cfg.rules.mode = GAMEMODE_CREATIVE;
    hit(b);
    CHECK_EQ_INT(s_hurts, 1); /* creative: nothing */
    g_srv->cfg.rules.mode = GAMEMODE_SURVIVAL;
    bots_run(0.5);
    hit(b);
    CHECK_EQ_INT(s_hurts, 2);
    /* BOB dies of it: all are told */
    g_bot[A].last_text[0] = '\0';
    bots_move_flags(B, x + 1.5f, y, z, NET_F_DEAD);
    bots_run(0.5);
    CHECK_EQ_INT(strcmp(g_bot[A].last_text, "BOB WAS KILLED BY ALICE"), 0);
    bots_run(0.5);
    hit(b); /* the dead: nothing */
    CHECK_EQ_INT(s_hurts, 2);
    /* BOB back, hit, then dies long after: not ALICE's kill */
    bots_move_flags(B, x + 1.5f, y, z, NET_F_RESPAWN);
    bots_run(0.5);
    bots_move(B, x + 1.5f, y, z);
    bots_run(0.5);
    hit(b);
    CHECK_EQ_INT(s_hurts, 3);
    bots_run(SRV_PVP_KILL_SECS + 1.0);
    g_bot[A].last_text[0] = 0;
    bots_move_flags(B, x + 1.5f, y, z, NET_F_DEAD);
    bots_run(0.5);
    CHECK_EQ_INT(g_bot[A].last_text[0], 0);
    g_bots_event = NULL;
    bots_server_stop();
}

void test_mp1_pvp(void)
{
    wire();
    ray();
    cfg();
    served();
}
