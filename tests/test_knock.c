#include <math.h>
#include <string.h>

#include "knock.h"
#include "monster.h"
#include "srvbots.h"
#include "test.h"

/* mp-: a monster's hit on a server knocks the player away from it
 * (knock.h): the server says which way, the push dies away. */

static int s_hurts;
static NetHurt s_hurt;

static void on_event(int b, const NetEvent *ev)
{
    if (b == 0 && ev->type == NETC_EV_HURT) {
        s_hurts++;
        s_hurt = ev->hurt;
    }
}

static void pushed(void)
{
    int8_t kx, kz;
    Knock k = {0.0f, 0.0f};
    float vx, vz, moved = 0.0f;
    int i;

    knock_from(5.0f, 5.0f, 3.0f, 5.0f, &kx, &kz); /* hit from +x: knocked to -x */
    CHECK_EQ_INT(kx, -(int)(KNOCK_SPEED * KNOCK_ONE));
    CHECK_EQ_INT(kz, 0);
    knock_from(0.0f, 0.0f, 1.0f, 1.0f, &kx, &kz); /* along the diagonal */
    CHECK_EQ_INT(kx == kz && kx > 0 && kx < (int)(KNOCK_SPEED * KNOCK_ONE), 1);
    knock_from(2.0f, 2.0f, 2.0f, 2.0f, &kx, &kz); /* right on top: still a way */
    CHECK_EQ_INT(kx != 0 || kz != 0, 1);

    knock_hit(&k, -(int8_t)(KNOCK_SPEED * KNOCK_ONE), 0);
    for (i = 0; i < 60; i++) { /* a second of frames, standing still */
        vx = vz = 0.0f;
        knock_walk(&k, &vx, &vz, 1.0f / 60.0f);
        moved += vx / 60.0f;
        CHECK_EQ_INT(vz == 0.0f && vx <= 0.0f, 1);
    }
    CHECK_EQ_INT(k.vx == 0.0f && k.vz == 0.0f, 1); /* it died away */
    CHECK_EQ_INT(moved < -0.4f && moved > -0.7f, 1); /* about half a block back */
}

/* The real server: a ghoul beside bot 0, on its +x side, hits it: the
 * hurt says knocked to -x. */
static void served(void)
{
    float x, y, z;
    Creature *g;
    int i;

    s_hurts = 0;
    g_bots_event = on_event;
    CHECK_EQ_INT(bots_server(true), 1);
    g_srv->cfg.rules.mode = GAMEMODE_SURVIVAL;
    CHECK_EQ_INT(bots_connect(0, 0x7F000041u, "bitten", 41), 1);
    x = net_unfix(g_bot[0].nc.welcome.pos.x);
    y = net_unfix(g_bot[0].nc.welcome.pos.y);
    z = net_unfix(g_bot[0].nc.welcome.pos.z);
    bots_run(0.3);
    for (i = 0; i < CREATURE_MAX && g_srv->cs.c[i].live; i++)
        ;
    CHECK_EQ_INT(i < CREATURE_MAX, 1);
    if (i == CREATURE_MAX)
        return;
    g = &g_srv->cs.c[i];
    memset(g, 0, sizeof *g);
    g->live = true;
    g->kind = CREATURE_GHOUL;
    g->x = x + 0.7f;
    g->y = y;
    g->z = z + 0.1f;
    g->t = -1.0f;
    g->rng = 7u;
    g->think = 5.0f;
    bots_run(0.3);
    CHECK_EQ_INT(s_hurts >= 1, 1);
    CHECK_EQ_INT(s_hurt.damage, MONSTER_GHOUL_HIT);
    CHECK_EQ_INT(s_hurt.kx < -(int)(KNOCK_ONE * KNOCK_SPEED / 2), 1); /* away: to -x */
    CHECK_EQ_INT(fabsf((float)s_hurt.kz) < fabsf((float)s_hurt.kx), 1);
    g_bots_event = NULL;
    bots_server_stop();
}

void test_knock(void)
{
    pushed();
    served();
}
