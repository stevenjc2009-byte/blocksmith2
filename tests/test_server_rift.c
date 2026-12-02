#include <math.h>

#include "block.h"
#include "srvbots.h"
#include "test.h"
#include "under_portal.h"

/* mp-: a server has the one world, no underworld: a rift is never lit
 * there. The game on a server does not light one (under_portal_allow());
 * the server refuses a rift cell from any player and puts the cell back,
 * though it takes the other blocks put beside it. */

void test_server_rift(void)
{
    int x, y, z, was;

    CHECK_EQ_INT(bots_server(true), 1);
    CHECK_EQ_INT(bots_connect(0, 0x7F000061u, "gatemaker", 61), 1);
    x = (int)floorf(net_unfix(g_bot[0].nc.welcome.pos.x));
    y = (int)floorf(net_unfix(g_bot[0].nc.welcome.pos.y));
    z = (int)floorf(net_unfix(g_bot[0].nc.welcome.pos.z));
    bots_move(0, (float)x + 0.5f, (float)y, (float)z + 0.5f);
    bots_run(0.5);
    was = world_get(&g_srv->world, x + 2, y + 1, z);
    bots_clear(0);
    netclient_edit(&g_bot[0].nc, x + 2, y + 1, z, BLOCK_RIFT, 0);
    netclient_edit(&g_bot[0].nc, x + 2, y + 1, z + 1, BLOCK_OBSIDIAN, 0);
    bots_run(0.3);
    CHECK_EQ_INT(world_get(&g_srv->world, x + 2, y + 1, z), was); /* refused */
    CHECK_EQ_INT(bots_edit_at(0, x + 2, y + 1, z), was);           /* and put back */
    CHECK_EQ_INT(world_get(&g_srv->world, x + 2, y + 1, z + 1), BLOCK_OBSIDIAN);
    bots_server_stop();
}
