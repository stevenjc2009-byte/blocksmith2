#include <string.h>

#include "creature.h"
#include "net_frame.h"
#include "net_list.h"
#include "srvbots.h"
#include "test.h"

/* mp-: creature traffic. A creature goes to a player only when it moved,
 * turned or changed state since the last send to that player; near ones
 * (within SRV_THING_NEAR) at every send (10 Hz), far ones at every other
 * send (5 Hz). The server's bytes are read here, not by the bot. */

static NetRx s_rx;   /* large: off the stack */
static NetThings s_m;

/* Move creature 0 by dx each send, `sends` times; how many entries for it
 * reached the player. */
static int creature_sends(int b, int sends, float dx)
{
    Creature *k = &g_srv->dim[0].cs.c[0];
    int got = 0, i;

    for (i = 0; i < sends; i++) {
        const uint8_t *p;
        int n, len;

        k->x += dx;
        srv_send_all(g_srv);
        while ((n = srv_output(g_srv, g_bot[b].id, &p)) > 0) {
            int k2 = netrx_push(&s_rx, p, n);

            srv_sent(g_srv, g_bot[b].id, k2);
            while ((len = netrx_frame(&s_rx, &p)) > 0) {
                if (p[0] == NET_S_CREATURES && net_get_things(p, len, NET_S_CREATURES, &s_m)) {
                    int e;

                    for (e = 0; e < s_m.n; e++)
                        got += s_m.e[e].id == 0 && !(s_m.e[e].mask & NET_T_GONE);
                }
                netrx_pop(&s_rx);
            }
            if (k2 == 0)
                break;
        }
    }
    return got;
}

void test_server_things(void)
{
    SrvConn *c;
    Creature *k;
    int i;

    CHECK_EQ_INT(bots_server(true), 1);
    CHECK_EQ_INT(bots_connect(0, 0x7F000005u, "herder", 7), 1);
    bots_run(0.5);
    c = srv_conn(g_srv, g_bot[0].id);
    CHECK_EQ_INT(c != NULL, 1);
    if (!c)
        return;
    netrx_init(&s_rx);
    for (i = 0; i < CREATURE_MAX; i++)
        g_srv->dim[0].cs.c[i].live = false;
    k = &g_srv->dim[0].cs.c[0];
    memset(k, 0, sizeof *k);
    k->live = true;
    k->kind = CREATURE_PIG;
    k->x = c->x + 5.0f, k->y = c->y, k->z = c->z;

    CHECK_EQ_INT(creature_sends(0, 1, 0.0f), 1);    /* it is new */
    CHECK_EQ_INT(creature_sends(0, 10, 0.0f), 0);   /* standing still: nothing */
    CHECK_EQ_INT(creature_sends(0, 10, 0.25f), 10); /* near and moving: 10 Hz */
    k->yaw += 1.0f;
    CHECK_EQ_INT(creature_sends(0, 1, 0.0f), 1);    /* turned */
    k->walking = true;
    CHECK_EQ_INT(creature_sends(0, 1, 0.0f), 1);    /* changed state */

    k->x = c->x + 40.0f; /* far (past SRV_THING_NEAR, inside SRV_THING_RANGE) */
    creature_sends(0, 2, 0.0f);
    CHECK_EQ_INT(creature_sends(0, 10, 0.25f), 5);  /* far and moving: 5 Hz */
    CHECK_EQ_INT(creature_sends(0, 10, 0.0f), 0);   /* far and still: nothing */
    bots_server_stop();
}
