#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#include "block.h"
#include "box.h"
#include "invite.h"
#include "srvbots.h"
#include "test.h"
#include "world_coords.h"

/* mp-: the server's admin keys on the bots test_server() left playing:
 * kick closes the socket, a ban turns the player away (its address and its
 * id) and outlasts a restart, the world's edits and chests outlast it too,
 * the dashboard shows who is on. */

enum { A, B, C };

static void test_kick(void)
{
    int sb = g_bot[B].nc.welcome.slot;

    bots_clear(A);
    CHECK_EQ_INT(srv_kick(g_srv, sb, "KICKED"), 1);
    bots_pump();
    CHECK_EQ_INT(g_bot[B].closed_by_server, 1); /* its socket closed */
    CHECK_EQ_INT(g_bot[B].open, 0);
    CHECK_EQ_INT(g_srv->player[sb] == NULL, 1);
    CHECK_EQ_INT(g_bot[A].nc.remote[sb].present, 0); /* the others know */
    CHECK_EQ_INT(srv_players(g_srv), 2);
}

static void test_ban(void)
{
    char text[4096], *log;
    int sc = g_bot[C].nc.welcome.slot;

    CHECK_EQ_INT(srv_ban(g_srv, sc), 1);
    bots_pump();
    CHECK_EQ_INT(g_bot[C].closed_by_server, 1);
    CHECK_EQ_INT(g_srv->bans_n, 1);
    /* a local address is never banned by address (a tunnel's), only by id: the
     * same one gets in the door and is turned away; so is another address */
    CHECK_EQ_INT(bots_connect(C, 0x7F000002u, "carol", 3), 1);
    CHECK_EQ_INT(g_bot[C].nc.reject_code, NET_REJ_BANNED);
    bots_run(0.2);
    CHECK_EQ_INT(bots_connect(C, 0x7F000009u, "carol", 3), 1);
    CHECK_EQ_INT(bots_events(C, NETC_EV_REJECTED), 1);
    CHECK_EQ_INT(g_bot[C].nc.reject_code, NET_REJ_BANNED);
    bots_run(0.2);
    CHECK_EQ_INT(g_bot[C].open, 0);
    CHECK_EQ_INT(srv_players(g_srv), 1);

    CHECK_EQ_INT(srv_admin(g_srv, "u", text, sizeof text), 1); /* the ban list */
    CHECK_EQ_INT(strstr(text, "CAROL") != NULL, 1);
    srv_dash_text(g_srv, text, sizeof text);
    log = strstr(text, "\nLOG\n");
    CHECK_EQ_INT(log != NULL, 1);
    if (log)
        *log = 0; /* the players table only */
    CHECK_EQ_INT(strstr(text, "ALICE") != NULL, 1);
    CHECK_EQ_INT(strstr(text, "CAROL") == NULL, 1); /* gone from the players */
    CHECK_EQ_INT(srv_admin(g_srv, "k nobody", text, sizeof text), 0);
    CHECK_EQ_INT(srv_admin(g_srv, "i 203.0.113.5", text, sizeof text), 1); /* a public address's code */
    {
        const char *code = strstr(text, "code ");
        char word[INVITE_TEXT + 4] = "";
        uint32_t ip = 0;
        int port = 0;

        if (code)
            sscanf(code + 5, "%19s", word);
        CHECK_EQ_INT(invite_read(word, &ip, &port), 1);
        CHECK_EQ_INT(ip == 0xCB007105u && port == g_srv->cfg.port, 1);
    }
    CHECK_EQ_INT(srv_admin(g_srv, "i not.an.address", text, sizeof text), 0);
}

/* Stop and start again: bans, edits, the chest and where A was all kept. */
static void test_restart(void)
{
    int x = g_chest[0], y = g_chest[1], z = g_chest[2];
    float ax = g_srv->player[g_bot[A].nc.welcome.slot]->x;
    const NetCellEdit *e;
    const Box *box;
    char text[256];
    int n, i, found = 0;

    bots_server_stop();
    CHECK_EQ_INT(bots_server(false), 1);
    CHECK_EQ_INT(g_srv->bans_n, 1);
    CHECK_EQ_INT(bots_connect(C, 0x7F000009u, "carol", 3), 1);
    CHECK_EQ_INT(g_bot[C].nc.reject_code, NET_REJ_BANNED);
    bots_run(0.2);

    CHECK_EQ_INT(bots_connect(A, 0x7F000001u, "alice", 1), 1);
    CHECK_EQ_INT(g_bot[A].nc.phase, NETC_PLAYING);
    CHECK_NEAR(net_unfix(g_bot[A].nc.welcome.pos.x), ax, 0.05); /* back where it was */
    CHECK_EQ_INT(world_get(&g_srv->dim[0].world, x, y, z), BLOCK_CHEST);
    n = netclient_chunk_edits(&g_bot[A].nc, block_to_chunk(x), block_to_chunk(z), &e);
    for (i = 0; i < n; i++)
        found += e[i].cell == net_cell(block_to_local(x), y, block_to_local(z)) && e[i].block == BLOCK_CHEST;
    CHECK_EQ_INT(found, 1); /* and A was sent it on joining */
    box = box_at(&g_srv->dim[0].world.boxes, x, y, z);
    CHECK_EQ_INT(box != NULL, 1);
    CHECK_EQ_INT(box ? box->count[0] : 0, 5);

    CHECK_EQ_INT(srv_admin(g_srv, "u 0", text, sizeof text), 1); /* unban */
    CHECK_EQ_INT(g_srv->bans_n, 0);
    CHECK_EQ_INT(bots_connect(C, 0x7F000002u, "carol", 3), 1);
    CHECK_EQ_INT(g_bot[C].nc.phase, NETC_PLAYING);
    bots_server_stop();
    CHECK_EQ_INT(bots_server(false), 1);
    CHECK_EQ_INT(g_srv->bans_n, 0); /* the unban was kept too */
    bots_server_stop();
    free(g_srv);
    g_srv = NULL;
}

void test_server_admin(void)
{
    test_kick();
    test_ban();
    test_restart();
}
