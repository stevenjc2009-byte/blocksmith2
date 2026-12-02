#include <math.h>
#include <stdio.h>
#include <string.h>

#include "block.h"
#include "bsbot.h"
#include "circ.h"

/* mp-: what bsbot's "play" bots do together (bsbot.h): stand, walk round,
 * dig and fill back, put down a chest and fill it, throw a lever that
 * lights a lamp the server's circuits run, chat, and check each
 * saw the others do it. A "far" bot walks 150 blocks off first and must
 * be told nothing of them. */

static BsBot g_b[BSBOT_MAX];

static int floori(float v)
{
    return (int)floorf(v);
}

/* Bytes a second a bot, in and out, over secs of the first n bots doing
 * step(i, t) every 0.1 s. */
static void measure(int n, int total, double secs, bool walk, float *in, float *out)
{
    unsigned long in0 = 0, out0 = 0, in1 = 0, out1 = 0;
    float cx[BSBOT_MAX], cz[BSBOT_MAX];
    double t;
    int i;

    for (i = 0; i < n; i++) {
        in0 += g_b[i].nc.bytes_in;
        out0 += g_b[i].nc.bytes_out;
        cx[i] = g_b[i].x - 3.0f; /* a ring of 3 blocks round where it stands */
        cz[i] = g_b[i].z;
    }
    for (t = 0.0; t < secs; t += 0.1) {
        for (i = 0; walk && i < n; i++) {
            float a = (float)t * 1.4f + (float)i; /* 4.2 blocks a second */

            bsbot_move(&g_b[i], cx[i] + 3.0f * cosf(a), g_b[i].y, cz[i] + 3.0f * sinf(a), a);
        }
        bsbot_run(g_b, total, 0.1);
    }
    for (i = 0; i < n; i++) {
        in1 += g_b[i].nc.bytes_in;
        out1 += g_b[i].nc.bytes_out;
    }
    *in = (float)(in1 - in0) / (float)secs / (float)n;
    *out = (float)(out1 - out0) / (float)secs / (float)n;
}

static void far_walk(BsBot *f, int total)
{
    int i;

    f->nc.state.flags |= NET_F_RIDE; /* 11 blocks a second: only a cart or boat goes so fast */
    for (i = 0; i < 137; i++) {
        bsbot_move(f, f->x + 1.1f, f->y, f->z, 0.0f);
        bsbot_run(g_b, total, 0.1);
    }
    f->nc.state.flags &= (uint8_t)~NET_F_RIDE;
}

/* Does bot j have bot k where k is? */
static bool sees(const BsBot *j, const BsBot *k)
{
    const NetRemote *r = &j->nc.remote[k->nc.welcome.slot];

    return r->seen && fabsf(net_unfix(r->pos.x) - k->x) < 1.5f && fabsf(net_unfix(r->pos.z) - k->z) < 1.5f;
}

static void watch(int total, int x, int y, int z)
{
    int i;

    for (i = 0; i < total; i++) {
        g_b[i].edit_at[0] = x;
        g_b[i].edit_at[1] = y;
        g_b[i].edit_at[2] = z;
        g_b[i].edit_hits = 0;
        g_b[i].edits_seen = 0;
        g_b[i].edit_block = -1;
    }
}

/* Bot 1 lays a lever, three dust and a lamp on a stone floor two cells
 * on, and throws the lever: how many of the others (not the far one) are
 * sent the lamp lit, by the server's circuits. */
static int lamp(int n, int total)
{
    int x = floori(g_b[0].x), y = floori(g_b[0].y), z = floori(g_b[0].z) + 2, i, lit = 0;
    NetClient *nc = &g_b[0].nc;

    for (i = 0; i <= 4; i++) {
        netclient_edit(nc, x + i, y - 1, z, BLOCK_STONE, 0);
        netclient_edit(nc, x + i, y, z, BLOCK_AIR, 0);
        netclient_edit(nc, x + i, y + 1, z, BLOCK_AIR, 0);
    }
    netclient_edit(nc, x, y, z, BLOCK_LEVER, 0);
    for (i = 1; i <= 3; i++)
        netclient_edit(nc, x + i, y, z, BLOCK_RED_DUST, 0);
    netclient_edit(nc, x + 4, y, z, BLOCK_LAMP, 0);
    bsbot_run(g_b, total, 1.0);
    watch(total, x + 4, y, z);
    netclient_edit(nc, x, y, z, BLOCK_LEVER, CIRC_ON);
    bsbot_run(g_b, total, 1.0);
    for (i = 1; i < n; i++)
        lit += g_b[i].edit_block == BLOCK_LAMP_LIT;
    return lit;
}

bool bsbot_play(int n, double secs, bool far)
{
    int total, i, k, x, y, z, edits_ok = 0, moves_ok = 0, moves_n = 0, chat_ok = 0, chats[BSBOT_MAX];
    int far_edits = 0, far_saw = 0, lit;
    float idle_in, idle_out, walk_in, walk_out;
    double part = secs / 3.0 < 3.0 ? 3.0 : secs / 3.0;
    bool chest = false, ok;
    char name[16];

    n = n < 2 ? 2 : n > BSBOT_MAX - 1 ? BSBOT_MAX - 1 : n;
    total = n + (far ? 1 : 0);
    for (i = 0; i < total; i++) {
        snprintf(name, sizeof name, i < n ? "BOT%d" : "FARBOT", i + 1);
        if (!bsbot_open(&g_b[i], (uint8_t)(i < n ? i + 1 : 99), name)) {
            printf("bsbot: no server at port %d\n", g_bs_port);
            return false;
        }
    }
    if (!bsbot_join_all(g_b, total, 10.0)) {
        printf("bsbot: not all joined\n");
        return false;
    }
    printf("bsbot: %d bots joined (%s ...)\n", total, g_b[0].nc.welcome.name);
    if (far)
        far_walk(&g_b[n], total);
    bsbot_run(g_b, total, 1.0);
    measure(n, total, part, false, &idle_in, &idle_out);
    measure(n, total, part, true, &walk_in, &walk_out);
    bsbot_run(g_b, total, 0.5);
    for (i = 0; i < n; i++) /* each sees the others where they are */
        for (k = 0; k < n; k++)
            if (k != i) {
                moves_n++;
                moves_ok += sees(&g_b[i], &g_b[k]);
            }
    if (far)
        for (k = 0; k < n; k++)
            far_saw += g_b[n].nc.remote[g_b[k].nc.welcome.slot].seen;

    /* bot 1 digs under itself and fills it back */
    x = floori(g_b[0].x);
    y = floori(g_b[0].y) - 1;
    z = floori(g_b[0].z);
    watch(total, x, y, z);
    netclient_edit(&g_b[0].nc, x, y, z, BLOCK_AIR, 0);
    bsbot_run(g_b, total, 1.0);
    netclient_edit(&g_b[0].nc, x, y, z, BLOCK_STONE, 0);
    bsbot_run(g_b, total, 1.0);
    for (i = 1; i < n; i++)
        edits_ok += g_b[i].edit_hits >= 2;
    if (far)
        far_edits = g_b[n].edits_seen;

    /* bot 2 puts down a chest and fills it; it stays (the restart test) */
    x = floori(g_b[1].x) + 1;
    y = floori(g_b[1].y);
    z = floori(g_b[1].z);
    netclient_edit(&g_b[1].nc, x, y, z, BLOCK_CHEST, 0);
    bsbot_run(g_b, total, 0.5);
    netclient_box_open(&g_b[1].nc, x, y, z);
    bsbot_run(g_b, total, 0.5);
    netclient_box_slot(&g_b[1].nc, x, y, z, 0, BLOCK_DIRT, 3);
    netclient_box_close(&g_b[1].nc);
    bsbot_run(g_b, total, 0.5);
    chest = g_b[1].boxes_seen >= 1;

    /* bot 1 throws a lever; the others see the lamp light */
    lit = lamp(n, total);
    if (far)
        far_edits += g_b[n].edits_seen;

    /* the last one chats */
    for (i = 0; i < total; i++)
        chats[i] = g_b[i].chats_seen;
    netclient_chat(&g_b[n - 1].nc, "hello from a bot");
    bsbot_run(g_b, total, 1.0);
    for (i = 0; i < total; i++)
        chat_ok += g_b[i].chats_seen > chats[i];
    if (far)
        far_edits += g_b[n].edits_seen;

    printf("bsbot: idle    in %.0f B/s  out %.0f B/s  a bot\n", idle_in, idle_out);
    printf("bsbot: walking in %.0f B/s  out %.0f B/s  a bot\n", walk_in, walk_out);
    printf("bsbot: moves seen %d/%d, dig seen %d/%d, chest %s, lamp lit for %d/%d, chat heard %d/%d\n", moves_ok,
           moves_n, edits_ok, n - 1, chest ? "opened" : "NOT OPENED", lit, n - 1, chat_ok, total);
    if (far)
        printf("bsbot: far bot told of %d edits, saw %d players (both should be 0)\n", far_edits, far_saw);
    printf("KEPT %d %d %d %d\n", x, y, z, BLOCK_CHEST);
    ok = moves_ok == moves_n && edits_ok == n - 1 && chest && lit == n - 1 && chat_ok == total && far_edits == 0 && far_saw == 0;
    for (i = 0; i < total; i++) {
        ok = ok && !g_b[i].gone;
        bsbot_close(&g_b[i]);
    }
    printf("bsbot: %s\n", ok ? "PASS" : "FAIL");
    return ok;
}
