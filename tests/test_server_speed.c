#include <math.h>

#include "potion.h"
#include "sprint.h"
#include "srvbots.h"
#include "walk.h"
#include "test.h"

/* mp-: how fast the server lets a player move (srv.h SRV_*_MAX): a player
 * going as the game lets it is never put back; one going faster than the
 * way it is moving allows, for longer than a burst, is, back to where it
 * was. Walking, riding (NET_F_RIDE), falling and rising each have a limit. */

enum { A };

static float s_x, s_y, s_z; /* where bot A says it is */
static bool s_up;            /* a server is running (g_srv stays set after a stop) */

/* Bot A moves (dx, dy, dz) blocks a second for secs, a state every 0.1 s;
 * returns how many times the server put it back. */
static int go(float dx, float dy, float dz, uint8_t flags, double secs)
{
    int i, n = (int)(secs * 10.0 + 0.5), before = bots_events(A, NETC_EV_TELEPORT);

    for (i = 0; i < n; i++) {
        s_x += dx * 0.1f;
        s_y += dy * 0.1f;
        s_z += dz * 0.1f;
        bots_move_flags(A, s_x, s_y, s_z, flags);
        bots_run(0.1);
    }
    return bots_events(A, NETC_EV_TELEPORT) - before;
}

/* A fresh server and bot A on it, standing where it joined. */
static const SrvConn *fresh(void)
{
    if (s_up)
        bots_server_stop();
    s_up = bots_server(true);
    if (!s_up || !bots_connect(A, 0x7F000041u, "runner", 41))
        return NULL;
    s_x = net_unfix(g_bot[A].nc.welcome.pos.x);
    s_y = net_unfix(g_bot[A].nc.welcome.pos.y);
    s_z = net_unfix(g_bot[A].nc.welcome.pos.z);
    bots_move(A, s_x, s_y, s_z);
    bots_run(0.5);
    bots_clear(A);
    return g_srv->player[g_bot[A].nc.welcome.slot];
}

void test_server_speed(void)
{
    const SrvConn *p;
    float start;

    p = fresh();
    CHECK_EQ_INT(p != NULL, 1);
    if (p == NULL)
        return;

    /* legal: walking, a hit's push on top, riding, a long fall, a hop and the kick out of water */
    CHECK_EQ_INT(go(4.3f, 0, 0, 0, 10.0), 0);
    CHECK_EQ_INT(go(0, 0, 8.3f, 0, 5.0), 0); /* walk speed plus a knock-back */
    CHECK_EQ_INT(go(WALK_SPEED * SPRINT_SCALE * POTION_SPEED_X + PLAYER_CURRENT, 0, 0, 0, 10.0), 0); /* PLAY-8: sprinting with swiftness, in a current */
    CHECK_EQ_INT(go(11.0f, 0, 0, NET_F_RIDE, 10.0), 0);
    CHECK_EQ_INT(go(0, 8.4f, 0, 0, 1.0), 0);
    CHECK_EQ_INT(go(0, 12.0f, 0, 0, 1.0), 0);
    CHECK_EQ_INT(go(0, -40.0f, 0, 0, 1.5), 0); /* terminal velocity */
    CHECK_EQ_INT(go(0, 0, 0, 0, 1.0), 0);      /* standing still after: nothing */
    CHECK_NEAR(p->x, s_x, 0.2);
    CHECK_NEAR(p->y, s_y, 0.2);

    /* too fast on foot: 12 a second was fine for the old 40 */
    p = fresh();
    start = s_x;
    CHECK_EQ_INT(go(12.0f, 0, 0, 0, 5.0) >= 1, 1);
    CHECK_EQ_INT(p != NULL && p->x < s_x - 20.0f, 1); /* put back, not carried along */
    CHECK_EQ_INT(p != NULL && p->x >= start - 0.5f, 1);

    /* too fast riding: 20 a second */
    p = fresh();
    CHECK_EQ_INT(go(20.0f, 0, 0, NET_F_RIDE, 5.0) >= 1, 1);
    CHECK_EQ_INT(p != NULL && p->x < s_x - 30.0f, 1);

    /* too fast down: 80 a second */
    p = fresh();
    CHECK_EQ_INT(go(0, -80.0f, 0, 0, 1.0) >= 1, 1);
    CHECK_EQ_INT(p != NULL && p->y > s_y + 20.0f, 1);

    /* too fast up: 30 a second (no flying) */
    p = fresh();
    CHECK_EQ_INT(go(0, 30.0f, 0, 0, 2.0) >= 1, 1);
    CHECK_EQ_INT(p != NULL && p->y < s_y - 20.0f, 1);

    /* a burst is no trouble: 4 blocks in a tenth of a second after standing */
    p = fresh();
    bots_run(1.0);
    CHECK_EQ_INT(go(40.0f, 0, 0, 0, 0.1), 0);

    bots_server_stop();
    s_up = false;
}
