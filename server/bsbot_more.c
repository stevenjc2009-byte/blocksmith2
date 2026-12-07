#include <math.h>
#include <stdio.h>
#include <string.h>

#include "block.h"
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

/* MP-2: CMDA types !WHO, then (op: once the console made it an admin,
 * which the script does as soon as it is on) !NIGHT. */
int bsbot_cmd(uint8_t id, bool op)
{
    static BsBot b;
    char who[NET_CHAT_MAX + 1];
    const char *want = op ? "CMDA MADE IT NIGHT" : "ONLY AN ADMIN CAN";

    if (!bsbot_open(&b, id, "CMDA"))
        return 4;
    if (!bsbot_join_all(&b, 1, 5.0))
        return 1;
    bsbot_run(&b, 1, 3.0); /* time for the console's O */
    netclient_chat(&b.nc, "!WHO");
    bsbot_run(&b, 1, 1.0);
    snprintf(who, sizeof who, "%s", b.last_chat);
    netclient_chat(&b.nc, "!NIGHT");
    bsbot_run(&b, 1, 1.0);
    printf("bsbot: CMDA !WHO -> %s, !NIGHT -> %s\n", who, b.last_chat);
    bsbot_close(&b);
    return !strncmp(who, "ON:", 3) && strstr(who, "CMDA") && !strcmp(b.last_chat, want) ? 0 : 1;
}

/* MP-3: in bed is a move's NET_F_SLEEP (netsleep.h). */
static void to_bed(BsBot *b)
{
    NetState st = b->nc.state;

    st.flags |= NET_F_SLEEP;
    netclient_set_state(&b->nc, &st);
}

int bsbot_sleep(uint8_t id)
{
    static BsBot b[2];
    char told[NET_CHAT_MAX + 1];

    if (!bsbot_open(&b[0], id, "SLPA") || !bsbot_open(&b[1], (uint8_t)(id + 1), "SLPB"))
        return 4;
    if (!bsbot_join_all(b, 2, 5.0))
        return 1;
    netclient_chat(&b[0].nc, "!NIGHT");
    bsbot_run(b, 2, 1.0);
    to_bed(&b[0]);
    bsbot_run(b, 2, 1.0);
    snprintf(told, sizeof told, "%s", b[1].last_chat);
    to_bed(&b[1]);
    bsbot_run(b, 2, 1.0);
    printf("bsbot: SLPA in bed -> %s; SLPB too -> %s\n", told, b[0].last_chat);
    bsbot_close(&b[0]);
    bsbot_close(&b[1]);
    return !strcmp(told, "SLPA IS IN BED (1 OF 2)") && !strcmp(b[0].last_chat, "THE NIGHT WAS SLEPT AWAY") ? 0 : 1;
}

/* MP-5: CLMA claims the chunk it stands in; CLMB, beside it, digs the
 * ground under CLMA and is told whose land it is. */
int bsbot_claim(uint8_t id)
{
    static BsBot b[2];
    char claimed[NET_CHAT_MAX + 1];
    float x, y, z;

    if (!bsbot_open(&b[0], id, "CLMA") || !bsbot_open(&b[1], (uint8_t)(id + 1), "CLMB"))
        return 4;
    if (!bsbot_join_all(b, 2, 5.0))
        return 1;
    x = net_unfix(b[0].nc.welcome.pos.x);
    y = net_unfix(b[0].nc.welcome.pos.y);
    z = net_unfix(b[0].nc.welcome.pos.z);
    bsbot_move(&b[0], x, y, z, 0.0f);
    bsbot_move(&b[1], x + 1.5f, y, z, 0.0f);
    bsbot_run(b, 2, 1.0);
    netclient_chat(&b[0].nc, "!CLAIM");
    bsbot_run(b, 2, 1.0);
    snprintf(claimed, sizeof claimed, "%s", b[0].last_chat);
    b[0].edit_at[0] = (int)floorf(x); /* CLMA sees the dig if the server took it */
    b[0].edit_at[1] = (int)floorf(y) - 1;
    b[0].edit_at[2] = (int)floorf(z);
    b[0].edit_hits = 0;
    netclient_edit(&b[1].nc, b[0].edit_at[0], b[0].edit_at[1], b[0].edit_at[2], BLOCK_AIR, 0);
    bsbot_run(b, 2, 1.0);
    printf("bsbot: CLMA !CLAIM -> %s; CLMB digs there -> %s, %s\n", claimed, b[1].last_chat,
           b[0].edit_hits ? "dug" : "not dug");
    bsbot_close(&b[0]);
    bsbot_close(&b[1]);
    return !strncmp(claimed, "CLAIMED X", 9) && !strcmp(b[1].last_chat, "THIS LAND IS CLMA'S") && !b[0].edit_hits
               ? 0
               : 1;
}

/* UI-1: MRKA saves "TOWER" for everyone and "STASH" for itself only (the
 * map keyboard's two buttons, waypoint.h); MRKB hears of the tower only. */
int bsbot_mark(uint8_t id)
{
    static BsBot b[2];
    NetMark m;

    if (!bsbot_open(&b[0], id, "MRKA") || !bsbot_open(&b[1], (uint8_t)(id + 1), "MRKB"))
        return 4;
    if (!bsbot_join_all(b, 2, 5.0))
        return 1;
    bsbot_run(b, 2, 0.5);
    b[1].marks_seen = 0;
    memset(&m, 0, sizeof m);
    m.index = 0;
    m.flags = NET_MARK_LIVE | NET_MARK_SHARED;
    m.x = 40;
    m.z = -12;
    snprintf(m.name, sizeof m.name, "TOWER");
    netclient_mark(&b[0].nc, &m);
    m.index = 1;
    m.flags = NET_MARK_LIVE;
    m.x = -7;
    snprintf(m.name, sizeof m.name, "STASH");
    netclient_mark(&b[0].nc, &m);
    bsbot_run(b, 2, 1.0);
    printf("bsbot: MRKA shares TOWER, keeps STASH -> MRKB told %d: %s of %s at %d,%d\n", b[1].marks_seen,
           b[1].last_mark.name, b[1].last_mark.owner, (int)b[1].last_mark.x, (int)b[1].last_mark.z);
    bsbot_close(&b[0]);
    bsbot_close(&b[1]);
    return b[1].marks_seen == 1 && !strcmp(b[1].last_mark.name, "TOWER") && !strcmp(b[1].last_mark.owner, "MRKA") &&
                   b[1].last_mark.x == 40 && b[1].last_mark.z == -12
               ? 0
               : 1;
}
