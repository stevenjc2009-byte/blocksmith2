#include <math.h>
#include <string.h>

#include "block.h"
#include "box.h"
#include "srvbots.h"
#include "test.h"

/* mp-: the dedicated server with three bots on it (srvbots.h): names made
 * unique, each sees the others move but only in range, block edits reach
 * the players near and no one far, edits out of reach are refused, chat
 * and a shared chest. test_server_admin() goes on with the same server. */

enum { A, B, C };

/* Where bot b stands now (its last move). */
static float g_srv_x[BOTS], g_srv_y[BOTS], g_srv_z[BOTS];
int g_chest[3];

static void place(int b, float x, float y, float z)
{
    g_srv_x[b] = x;
    g_srv_y[b] = y;
    g_srv_z[b] = z;
    bots_move(b, x, y, z);
}

static void join_three(void)
{
    int b;

    CHECK_EQ_INT(bots_server(true), 1);
    CHECK_EQ_INT(bots_connect(A, 0x7F000001u, "alice", 1), 1);
    CHECK_EQ_INT(bots_connect(B, 0x7F000001u, " Alice!", 2), 1); /* the same name */
    CHECK_EQ_INT(bots_connect(C, 0x7F000002u, "carol", 3), 1);
    for (b = A; b <= C; b++) {
        CHECK_EQ_INT(g_bot[b].nc.phase, NETC_PLAYING);
        CHECK_EQ_INT(bots_events(b, NETC_EV_WELCOME), 1);
        place(b, net_unfix(g_bot[b].nc.welcome.pos.x), net_unfix(g_bot[b].nc.welcome.pos.y),
              net_unfix(g_bot[b].nc.welcome.pos.z));
    }
    CHECK_EQ_INT(strcmp(g_bot[A].nc.welcome.name, "ALICE"), 0);
    CHECK_EQ_INT(strcmp(g_bot[B].nc.welcome.name, "ALICE") != 0, 1); /* made unique */
    CHECK_EQ_INT(strncmp(g_bot[B].nc.welcome.name, "ALICE", 5), 0);
    CHECK_EQ_INT(srv_players(g_srv), 3);
    bots_run(0.5);
    CHECK_EQ_INT(g_bot[A].nc.remote[g_bot[B].nc.welcome.slot].present, 1);
}

/* C goes 150 blocks east, 11 a second as a cart or boat does (the limit
 * for walking is lower: test_server_speed.c). */
static void c_walks_away(void)
{
    int i;

    for (i = 0; i < 137; i++) {
        g_srv_x[C] += 1.1f;
        bots_move_flags(C, g_srv_x[C], g_srv_y[C], g_srv_z[C], NET_F_RIDE);
        bots_run(0.1);
    }
    CHECK_EQ_INT(g_srv->player[g_bot[C].nc.welcome.slot] != NULL, 1);
    if (g_srv->player[g_bot[C].nc.welcome.slot])
        CHECK_NEAR(g_srv->player[g_bot[C].nc.welcome.slot]->x, g_srv_x[C], 0.1);
}

static void test_moves(void)
{
    int sa = g_bot[A].nc.welcome.slot;
    const NetRemote *seen_by_b = &g_bot[B].nc.remote[sa];

    place(A, g_srv_x[A] + 1.5f, g_srv_y[A], g_srv_z[A] - 0.5f);
    bots_run(0.5);
    CHECK_EQ_INT(seen_by_b->seen, 1); /* in range: B has A where it is */
    CHECK_NEAR(net_unfix(seen_by_b->pos.x), g_srv_x[A], 0.05);
    CHECK_NEAR(net_unfix(seen_by_b->pos.z), g_srv_z[A], 0.05);
    CHECK_EQ_INT(g_bot[C].nc.remote[sa].seen, 0); /* 150 blocks off: nothing */
    CHECK_EQ_INT(g_bot[C].nc.remote[sa].present, 1); /* but it knows A is on */
}

static void test_edits(void)
{
    int x = (int)floorf(g_srv_x[A]), y = (int)floorf(g_srv_y[A]) - 1, z = (int)floorf(g_srv_z[A]);
    int far_x = x + 20, far_was, b;

    for (b = A; b <= C; b++)
        bots_clear(b);
    CHECK_EQ_INT(world_get(&g_srv->dim[0].world, x, y, z) != BLOCK_AIR, 1); /* stood on */
    netclient_edit(&g_bot[A].nc, x, y, z, BLOCK_AIR, 0);
    bots_run(0.3);
    CHECK_EQ_INT(world_get(&g_srv->dim[0].world, x, y, z), BLOCK_AIR);
    CHECK_EQ_INT(bots_edit_at(B, x, y, z), BLOCK_AIR); /* B sees the hole */
    CHECK_EQ_INT(bots_edit_at(A, x, y, z), -1);        /* no echo to A */
    CHECK_EQ_INT(g_bot[C].edit_n, 0);                  /* nothing to far C */
    CHECK_EQ_INT((int)g_srv->edits_total, 1);

    /* 20 blocks off: refused, A told how it really is, B told nothing */
    far_was = world_get(&g_srv->dim[0].world, far_x, y, z);
    netclient_edit(&g_bot[A].nc, far_x, y, z, far_was == BLOCK_STONE ? BLOCK_DIRT : BLOCK_STONE, 0);
    bots_run(0.3);
    CHECK_EQ_INT(world_get(&g_srv->dim[0].world, far_x, y, z), far_was);
    CHECK_EQ_INT((int)g_srv->edits_refused, 1);
    CHECK_EQ_INT(bots_edit_at(A, far_x, y, z), far_was);
    CHECK_EQ_INT(bots_edit_at(B, far_x, y, z), -1);

    /* the hole becomes a chest A fills and B opens */
    g_chest[0] = x;
    g_chest[1] = y;
    g_chest[2] = z;
    netclient_edit(&g_bot[A].nc, x, y, z, BLOCK_CHEST, 0);
    bots_run(0.3);
    netclient_box_open(&g_bot[A].nc, x, y, z);
    bots_run(0.3);
    CHECK_EQ_INT(bots_events(A, NETC_EV_BOX), 1);
    netclient_box_slot(&g_bot[A].nc, x, y, z, 0, BLOCK_DIRT, 5);
    netclient_box_close(&g_bot[A].nc);
    bots_run(0.3);
    netclient_box_open(&g_bot[B].nc, x, y, z);
    bots_run(0.3);
    CHECK_EQ_INT(bots_events(B, NETC_EV_BOX), 1);
    CHECK_EQ_INT(g_bot[B].nc.box.slot[0].id, BLOCK_DIRT);
    CHECK_EQ_INT(g_bot[B].nc.box.slot[0].count, 5);
    netclient_box_close(&g_bot[B].nc);
}

static void test_chat(void)
{
    bots_clear(B);
    bots_clear(C);
    netclient_chat(&g_bot[A].nc, "hello all");
    bots_run(0.2);
    CHECK_EQ_INT(bots_events(B, NETC_EV_CHAT), 1);
    CHECK_EQ_INT(bots_events(C, NETC_EV_CHAT), 1); /* chat is for all */
    CHECK_EQ_INT(strstr(g_bot[B].last_text, "HELLO ALL") != NULL || strstr(g_bot[B].last_text, "hello all") != NULL,
                 1);
}

void test_server(void)
{
    join_three();
    c_walks_away();
    test_moves();
    test_edits();
    test_chat();
}
