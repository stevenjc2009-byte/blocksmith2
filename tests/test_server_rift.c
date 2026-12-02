#include <math.h>
#include <string.h>

#include "block.h"
#include "srvbots.h"
#include "test.h"
#include "under.h"
#include "under_link.h"
#include "under_portal.h"

/* und-: the underworld on a server. A rift cell is taken only in the
 * doorway of a whole frame (an unframed one is put back); standing in a
 * lit rift UNDER_PORTAL_TIME the server takes the player across; each
 * world's cells, creatures and players go only to those in it; who is
 * below is saved, and a rejoin puts them back there; dead below, RESPAWN
 * asks to go up first. (Before und-, every rift cell was refused.) */

enum { A, B };

static SrvConn *conn(int b)
{
    return &g_srv->conn[g_bot[b].id];
}

/* The bot where the server has it (after a crossing: the far rift). */
static void stay(int b)
{
    bots_move(b, conn(b)->x, conn(b)->y, conn(b)->z);
}

static void dead(int b)
{
    NetState st;

    memset(&st, 0, sizeof st);
    st.pos = g_bot[b].nc.state.pos;
    st.flags = NET_F_DEAD;
    netclient_set_state(&g_bot[b].nc, &st);
}

/* A whole frame round doorway g, put in the server's world above (its
 * doorway air). */
static void frame(const UnderGate *g)
{
    int u, v, c[3];

    for (v = -1; v <= UNDER_GATE_H; v++)
        for (u = -1; u <= UNDER_GATE_W; u++) {
            bool in = u >= 0 && u < UNDER_GATE_W && v >= 0 && v < UNDER_GATE_H;

            under_gate_cell(g, u, v, c);
            world_set(&g_srv->dim[UNDER_OVER].world, c[0], c[1], c[2], in ? BLOCK_AIR : BLOCK_OBSIDIAN);
        }
}

/* Are the live creatures bot b knows all live in world dim's, where the
 * server has them? */
static bool things_of(int b, int dim)
{
    const Creatures *cs = &g_srv->dim[dim].cs;
    int i;

    for (i = 0; i < CREATURE_MAX; i++) {
        const NetThing *t = &g_bot[b].nc.creature[i];

        if (!t->live)
            continue;
        if (!cs->c[i].live || fabsf(net_unfix(t->pos.x) - cs->c[i].x) > 4.0f ||
            fabsf(net_unfix(t->pos.z) - cs->c[i].z) > 4.0f)
            return false;
    }
    return true;
}

/* Bot b steps out of the rift and back in, then waits secs. */
static void step_in(int b, const float in[3], double secs)
{
    bots_move(b, in[0] + 3.0f, in[1], in[2]);
    bots_run(0.3);
    bots_move(b, in[0], in[1], in[2]);
    bots_run(secs);
}

void test_server_rift(void)
{
    UnderGate g;
    int x, y, z, was, u, v, c[3], ex, ey, ez;
    float here[3], below[3];
    uint8_t link1[UNDER_DAT_SIZE], link2[UNDER_DAT_SIZE];

    CHECK_EQ_INT(bots_server(true), 1);
    CHECK_EQ_INT(bots_connect(A, 0x7F000061u, "gatemaker", 61), 1);
    CHECK_EQ_INT(bots_connect(B, 0x7F000062u, "watcher", 62), 1);
    x = (int)floorf(net_unfix(g_bot[A].nc.welcome.pos.x));
    y = (int)floorf(net_unfix(g_bot[A].nc.welcome.pos.y));
    z = (int)floorf(net_unfix(g_bot[A].nc.welcome.pos.z));
    CHECK_EQ_INT(g_bot[A].nc.welcome.dim, UNDER_OVER); /* a new player starts above */
    bots_move(A, (float)x + 0.5f, (float)y, (float)z + 0.5f);
    bots_move(B, (float)x - 1.5f, (float)y, (float)z + 0.5f);
    bots_run(0.5);
    CHECK_EQ_INT(g_bot[B].nc.remote[g_bot[A].nc.welcome.slot].seen, 1); /* the same world: seen */

    /* An unframed rift cell is refused and put back; the obsidian is taken. */
    was = world_get(&g_srv->dim[UNDER_OVER].world, x - 3, y + 1, z);
    bots_clear(A);
    netclient_edit(&g_bot[A].nc, x - 3, y + 1, z, BLOCK_RIFT, 0);
    netclient_edit(&g_bot[A].nc, x - 3, y + 1, z + 1, BLOCK_OBSIDIAN, 0);
    bots_run(0.3);
    CHECK_EQ_INT(world_get(&g_srv->dim[UNDER_OVER].world, x - 3, y + 1, z), was);
    CHECK_EQ_INT(bots_edit_at(A, x - 3, y + 1, z), was);
    CHECK_EQ_INT(world_get(&g_srv->dim[UNDER_OVER].world, x - 3, y + 1, z + 1), BLOCK_OBSIDIAN);

    /* Arm 1: lit while joined. A whole frame; the lava poured lit it on
     * A's game, whose six rift cells the server takes and tells B of. */
    memset(&g, 0, sizeof g);
    g.at[0] = x + 3, g.at[1] = y, g.at[2] = z, g.axis = 0;
    frame(&g);
    bots_run(0.2);
    bots_clear(B);
    for (v = 0; v < UNDER_GATE_H; v++)
        for (u = 0; u < UNDER_GATE_W; u++) {
            under_gate_cell(&g, u, v, c);
            netclient_edit(&g_bot[A].nc, c[0], c[1], c[2], BLOCK_RIFT, 0);
        }
    bots_run(0.3);
    for (v = 0; v < UNDER_GATE_H; v++)
        for (u = 0; u < UNDER_GATE_W; u++) {
            under_gate_cell(&g, u, v, c);
            CHECK_EQ_INT(world_get(&g_srv->dim[UNDER_OVER].world, c[0], c[1], c[2]), BLOCK_RIFT);
            CHECK_EQ_INT(bots_edit_at(B, c[0], c[1], c[2]), BLOCK_RIFT);
        }

    /* Arm 2: across after UNDER_PORTAL_TIME in it, not before. */
    here[0] = (float)x + 4.0f, here[1] = (float)y, here[2] = (float)z + 0.5f;
    bots_move(A, here[0], here[1], here[2]);
    bots_clear(A);
    bots_run(UNDER_PORTAL_TIME - 0.5);
    CHECK_EQ_INT(conn(A)->dim, UNDER_OVER);
    CHECK_EQ_INT(bots_events(A, NETC_EV_DIM), 0);
    bots_run(1.0);
    CHECK_EQ_INT(conn(A)->dim, UNDER_BELOW);
    CHECK_EQ_INT(bots_events(A, NETC_EV_DIM), 1);
    CHECK_EQ_INT(g_bot[A].nc.dim, UNDER_BELOW);
    CHECK_EQ_INT(conn(A)->crossing, 0); /* its answer came */
    CHECK_EQ_INT(under_in_rift(&g_srv->dim[UNDER_BELOW].world, conn(A)->x, conn(A)->y, conn(A)->z), 1);
    below[0] = conn(A)->x, below[1] = conn(A)->y, below[2] = conn(A)->z;
    stay(A);
    bots_run(UNDER_PORTAL_TIME + 1.0); /* standing in the far rift: not back at once */
    CHECK_EQ_INT(conn(A)->dim, UNDER_BELOW);
    CHECK_EQ_INT(bots_events(A, NETC_EV_DIM), 1);

    /* Arm 3: nothing of the other world. A and B no longer see each
     * other; B's cell above is not sent A, nor A's below sent B; A's
     * creatures are the world below's. */
    CHECK_EQ_INT(g_bot[B].nc.remote[g_bot[A].nc.welcome.slot].seen, 0);
    CHECK_EQ_INT(g_bot[A].nc.remote[g_bot[B].nc.welcome.slot].seen, 0);
    CHECK_EQ_INT(things_of(A, UNDER_BELOW), 1);
    bots_clear(A);
    bots_clear(B);
    netclient_edit(&g_bot[B].nc, x - 1, y + 2, z, BLOCK_PLANKS, 0);
    ex = (int)floorf(below[0]) + 2, ey = (int)floorf(below[1]) + 3, ez = (int)floorf(below[2]);
    netclient_edit(&g_bot[A].nc, ex, ey, ez, BLOCK_PLANKS, 0);
    bots_run(0.5);
    CHECK_EQ_INT(world_get(&g_srv->dim[UNDER_OVER].world, x - 1, y + 2, z), BLOCK_PLANKS);
    CHECK_EQ_INT(bots_edit_at(A, x - 1, y + 2, z), -1);
    CHECK_EQ_INT(world_get(&g_srv->dim[UNDER_BELOW].world, ex, ey, ez), BLOCK_PLANKS);
    CHECK_EQ_INT(world_get(&g_srv->dim[UNDER_OVER].world, ex, ey, ez) != BLOCK_PLANKS, 1);
    CHECK_EQ_INT(bots_edit_at(B, ex, ey, ez), -1);

    /* Out of the far rift and in again: up, to the rift A lit. */
    step_in(A, below, UNDER_PORTAL_TIME + 0.5);
    CHECK_EQ_INT(conn(A)->dim, UNDER_OVER);
    CHECK_EQ_INT(g_bot[A].nc.dim, UNDER_OVER);
    CHECK_EQ_INT(under_in_rift(&g_srv->dim[UNDER_OVER].world, conn(A)->x, conn(A)->y, conn(A)->z), 1);
    CHECK_EQ_INT(fabsf(conn(A)->x - here[0]) < 3.0f && fabsf(conn(A)->z - here[2]) < 3.0f, 1);
    stay(A);
    bots_run(0.5);
    CHECK_EQ_INT(g_bot[B].nc.remote[g_bot[A].nc.welcome.slot].seen, 1); /* back: seen again */
    step_in(A, here, UNDER_PORTAL_TIME + 0.5); /* and down again, to the same rift below */
    CHECK_EQ_INT(conn(A)->dim, UNDER_BELOW);
    CHECK_EQ_INT(fabsf(conn(A)->x - below[0]) < 1.0f && fabsf(conn(A)->z - below[2]) < 1.0f, 1);
    stay(A);
    bots_run(0.3);

    /* Arm 4: saved, and a rejoin is below again, its cell and the pair of
     * rifts kept. */
    under_link_pack(&g_srv->link, link1);
    bots_server_stop();
    CHECK_EQ_INT(bots_server(false), 1);
    under_link_pack(&g_srv->link, link2);
    CHECK_EQ_INT(memcmp(link1, link2, UNDER_DAT_SIZE), 0);
    CHECK_EQ_INT(bots_connect(A, 0x7F000061u, "gatemaker", 61), 1);
    CHECK_EQ_INT(g_bot[A].nc.welcome.dim, UNDER_BELOW);
    CHECK_EQ_INT(g_bot[A].nc.dim, UNDER_BELOW);
    CHECK_EQ_INT(conn(A)->dim, UNDER_BELOW);
    CHECK_EQ_INT(fabsf(net_unfix(g_bot[A].nc.welcome.pos.x) - below[0]) < 1.0f, 1);
    stay(A);
    bots_run(0.5);
    CHECK_EQ_INT(world_get(&g_srv->dim[UNDER_BELOW].world, ex, ey, ez), BLOCK_PLANKS);
    CHECK_EQ_INT(bots_connect(B, 0x7F000062u, "watcher", 62), 1);
    CHECK_EQ_INT(g_bot[B].nc.welcome.dim, UNDER_OVER);

    /* Dead below: RESPAWN asks up first. Alive, the ask does nothing. */
    bots_clear(A);
    netclient_dim(&g_bot[A].nc, UNDER_OVER);
    bots_run(0.3);
    CHECK_EQ_INT(conn(A)->dim, UNDER_BELOW);
    CHECK_EQ_INT(bots_events(A, NETC_EV_DIM), 0);
    dead(A);
    bots_run(0.3);
    netclient_dim(&g_bot[A].nc, UNDER_OVER);
    bots_run(0.3);
    CHECK_EQ_INT(conn(A)->dim, UNDER_OVER);
    CHECK_EQ_INT(bots_events(A, NETC_EV_DIM), 1);
    CHECK_EQ_INT(fabsf(conn(A)->x - ((float)g_srv->spawn_x + 0.5f)) < 1.0f, 1);
    bots_server_stop();
}
