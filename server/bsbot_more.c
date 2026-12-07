#include <stdio.h>
#include <string.h>

#include "bsbot.h"

/* The v0.4.0 picks' bot modes (bsbot.h), for tools/mp-bots.sh. */

/* MP-1: A and B stand a block and a half apart; A hits B. */
int bsbot_pvp(uint8_t id, bool want)
{
    static BsBot b[2];
    float x, y, z;
    int i, slot = -1;

    if (!bsbot_open(&b[0], id, "PVPA") || !bsbot_open(&b[1], (uint8_t)(id + 1), "PVPB"))
        return 4;
    if (!bsbot_join_all(b, 2, 5.0))
        return 1;
    x = net_unfix(b[0].nc.welcome.pos.x);
    y = net_unfix(b[0].nc.welcome.pos.y);
    z = net_unfix(b[0].nc.welcome.pos.z);
    bsbot_move(&b[0], x, y, z, 0.0f);
    bsbot_move(&b[1], x + 1.5f, y, z, 0.0f);
    bsbot_run(b, 2, 1.0);
    for (i = 0; i < NET_SLOTS; i++)
        if (b[0].nc.remote[i].present && !strcmp(b[0].nc.remote[i].name, "PVPB"))
            slot = i;
    if (slot >= 0)
        netclient_pvp(&b[0].nc, slot);
    bsbot_run(b, 2, 1.0);
    printf("bsbot: PVPA hit PVPB (slot %d): %s\n", slot, b[1].hurts_seen ? "hurt" : "not hurt");
    bsbot_close(&b[0]);
    bsbot_close(&b[1]);
    return slot >= 0 && (b[1].hurts_seen > 0) == want ? 0 : 1;
}
