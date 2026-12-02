#include <math.h>
#include <stdio.h>

#include "block.h"
#include "bsbot.h"
#include "under.h"
#include "under_portal.h"

/* und-: bsbot rift and bsbot below (bsbot.h), for tools/mp-bots.sh. */

/* A whole frame beside the bot with its doorway cleared, then the six rift
 * cells (as the game sends them once lava lit it), and the bot stands in
 * it. The server should take it below after UNDER_PORTAL_TIME. */
int bsbot_rift(uint8_t id, const char *name)
{
    static BsBot b;
    UnderGate g;
    int x, y, z, u, v, c[3], dim;
    double t, t0;

    if (!bsbot_open(&b, id, name))
        return 4;
    if (!bsbot_join_all(&b, 1, 5.0))
        return 1;
    x = (int)floorf(net_unfix(b.nc.welcome.pos.x));
    y = (int)floorf(net_unfix(b.nc.welcome.pos.y));
    z = (int)floorf(net_unfix(b.nc.welcome.pos.z));
    bsbot_move(&b, (float)x + 0.5f, (float)y, (float)z + 0.5f, 0.0f);
    bsbot_run(&b, 1, 1.0);
    g.at[0] = x + 2, g.at[1] = y, g.at[2] = z, g.axis = 0;
    for (v = -1; v <= UNDER_GATE_H; v++)
        for (u = -1; u <= UNDER_GATE_W; u++) {
            bool in = u >= 0 && u < UNDER_GATE_W && v >= 0 && v < UNDER_GATE_H;

            under_gate_cell(&g, u, v, c);
            netclient_edit(&b.nc, c[0], c[1], c[2], in ? BLOCK_AIR : BLOCK_OBSIDIAN, 0);
        }
    bsbot_run(&b, 1, 0.5);
    for (v = 0; v < UNDER_GATE_H; v++)
        for (u = 0; u < UNDER_GATE_W; u++) {
            under_gate_cell(&g, u, v, c);
            netclient_edit(&b.nc, c[0], c[1], c[2], BLOCK_RIFT, 0);
        }
    bsbot_run(&b, 1, 0.5);
    bsbot_move(&b, (float)x + 3.0f, (float)y, (float)z + 0.5f, 0.0f);
    t0 = sock_now();
    for (t = 0.0; t < UNDER_PORTAL_TIME + 3.0 && b.nc.dim != UNDER_BELOW && !b.gone; t = sock_now() - t0)
        bsbot_run(&b, 1, 0.05);
    printf("bsbot: %s %s after %.1f s in the rift\n", name, b.nc.dim == UNDER_BELOW ? "went below" : "STAYED ABOVE",
           t);
    dim = b.nc.dim;
    bsbot_run(&b, 1, 0.5); /* stood at the far rift, its answer sent */
    bsbot_close(&b);
    return dim == UNDER_BELOW && t >= UNDER_PORTAL_TIME - 0.5 ? 0 : 1; /* across, and not before its time */
}

/* Joins: exit 0 if the server has it below (the world it left), and it is
 * sent the world below's cells. */
int bsbot_below(uint8_t id, const char *name)
{
    static BsBot b;
    int dim;

    if (!bsbot_open(&b, id, name))
        return 4;
    if (!bsbot_join_all(&b, 1, 5.0))
        return 1;
    dim = b.nc.welcome.dim;
    bsbot_run(&b, 1, 0.5);
    printf("bsbot: %s joined %s\n", name, dim == UNDER_BELOW ? "below" : "ABOVE");
    bsbot_close(&b);
    return dim == UNDER_BELOW ? 0 : 1;
}
