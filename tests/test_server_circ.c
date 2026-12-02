#include <math.h>
#include <string.h>

#include "block.h"
#include "block_door.h"
#include "circ.h"
#include "shape_world.h"
#include "srvbots.h"
#include "test.h"

/* mp-: circuits on a server. The server runs them for its world: a lever
 * one bot throws lights a lamp (through dust) and opens a powered door,
 * and the other bot is sent the lamp lit; a button is let go by the
 * server, and the lamp goes out again for both. */

enum { A, B };

static int s_x, s_y, s_z; /* A's feet cell */

static void put(int b, int x, int y, int z, int block, int state)
{
    netclient_edit(&g_bot[b].nc, x, y, z, block, state);
}

/* A stone floor at s_y - 1 from x .. x + n along s_z + dz, air over it
 * two high. */
static void ground(int n, int dz)
{
    int x;

    for (x = 0; x <= n; x++) {
        put(A, s_x + x, s_y - 1, s_z + dz, BLOCK_STONE, 0);
        put(A, s_x + x, s_y, s_z + dz, BLOCK_AIR, 0);
        put(A, s_x + x, s_y + 1, s_z + dz, BLOCK_AIR, 0);
    }
    bots_run(0.3);
}

static int srv_at(int x, int y, int z)
{
    return world_get(&g_srv->dim[0].world, x, y, z);
}

void test_server_circ(void)
{
    int lx, ly, lz, lamp;

    CHECK_EQ_INT(bots_server(true), 1);
    CHECK_EQ_INT(bots_connect(A, 0x7F000011u, "wirer", 11), 1);
    CHECK_EQ_INT(bots_connect(B, 0x7F000012u, "watcher", 12), 1);
    s_x = (int)floorf(net_unfix(g_bot[A].nc.welcome.pos.x));
    s_y = (int)floorf(net_unfix(g_bot[A].nc.welcome.pos.y));
    s_z = (int)floorf(net_unfix(g_bot[A].nc.welcome.pos.z));
    bots_move(A, (float)s_x + 0.5f, (float)s_y, (float)s_z + 0.5f);
    bots_move(B, (float)s_x + 0.5f, (float)s_y, (float)s_z - 1.5f);
    bots_run(0.5);

    /* a lever, three dust and a lamp in a row, two cells from A */
    ground(4, 2);
    lx = s_x, ly = s_y, lz = s_z + 2;
    lamp = lx + 4;
    put(A, lx, ly, lz, BLOCK_LEVER, 0);
    put(A, lx + 1, ly, lz, BLOCK_RED_DUST, 0);
    put(A, lx + 2, ly, lz, BLOCK_RED_DUST, 0);
    put(A, lx + 3, ly, lz, BLOCK_RED_DUST, 0);
    put(A, lamp, ly, lz, BLOCK_LAMP, 0);
    bots_run(0.5);
    CHECK_EQ_INT(srv_at(lamp, ly, lz), BLOCK_LAMP);
    bots_clear(B);

    /* A throws the lever: the server's circuits light the lamp; B sees it */
    put(A, lx, ly, lz, BLOCK_LEVER, CIRC_ON);
    bots_run(1.0);
    CHECK_EQ_INT(world_shape_state(&g_srv->dim[0].world, lx + 1, ly, lz), 15); /* the dust powered */
    CHECK_EQ_INT(srv_at(lamp, ly, lz), BLOCK_LAMP_LIT);
    CHECK_EQ_INT(bots_edit_at(B, lamp, ly, lz), BLOCK_LAMP_LIT);
    CHECK_EQ_INT(bots_edit_at(A, lamp, ly, lz), BLOCK_LAMP_LIT); /* the thrower too */

    /* and back off */
    bots_clear(B);
    put(A, lx, ly, lz, BLOCK_LEVER, 0);
    bots_run(1.0);
    CHECK_EQ_INT(srv_at(lamp, ly, lz), BLOCK_LAMP);
    CHECK_EQ_INT(bots_edit_at(B, lamp, ly, lz), BLOCK_LAMP);

    /* a button: pressed by A, let go by the server a second on */
    put(A, lx, ly, lz, BLOCK_BUTTON, 0);
    bots_run(0.5);
    bots_clear(A);
    bots_clear(B);
    put(A, lx, ly, lz, BLOCK_BUTTON, CIRC_ON);
    bots_run(0.6);
    CHECK_EQ_INT(srv_at(lamp, ly, lz), BLOCK_LAMP_LIT);
    CHECK_EQ_INT(bots_edit_at(B, lamp, ly, lz), BLOCK_LAMP_LIT);
    bots_run(2.0);
    CHECK_EQ_INT(world_shape_state(&g_srv->dim[0].world, lx, ly, lz) & CIRC_ON, 0); /* let go */
    CHECK_EQ_INT(bots_edit_at(A, lx, ly, lz), BLOCK_BUTTON); /* A told it came up */
    CHECK_EQ_INT(srv_at(lamp, ly, lz), BLOCK_LAMP);
    CHECK_EQ_INT(bots_edit_at(B, lamp, ly, lz), BLOCK_LAMP);

    /* a lever, dust and a wooden door two rows on: thrown, B sees it open */
    ground(3, 4);
    put(A, lx, ly, lz + 2, BLOCK_LEVER, 0);
    put(A, lx + 1, ly, lz + 2, BLOCK_RED_DUST, 0);
    put(A, lx + 2, ly, lz + 2, BLOCK_DOOR, 0);
    put(A, lx + 2, ly + 1, lz + 2, block_door_other(BLOCK_DOOR), 0);
    bots_run(0.5);
    CHECK_EQ_INT(srv_at(lx + 2, ly, lz + 2), BLOCK_DOOR);
    bots_clear(B);
    put(A, lx, ly, lz + 2, BLOCK_LEVER, CIRC_ON);
    bots_run(1.0);
    CHECK_EQ_INT(block_door_open(srv_at(lx + 2, ly, lz + 2)), 1);
    CHECK_EQ_INT(block_door_open(bots_edit_at(B, lx + 2, ly, lz + 2)), 1);
    CHECK_EQ_INT(block_door_open(bots_edit_at(B, lx + 2, ly + 1, lz + 2)), 1);
    bots_clear(B);
    put(A, lx, ly, lz + 2, BLOCK_LEVER, 0);
    bots_run(1.0);
    CHECK_EQ_INT(block_door_shut(srv_at(lx + 2, ly, lz + 2)), 1);
    CHECK_EQ_INT(block_door_shut(bots_edit_at(B, lx + 2, ly, lz + 2)), 1);
    bots_server_stop();
}
