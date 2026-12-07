#include <stdlib.h>
#include <string.h>

#include "net_frame.h"
#include "net_list.h"
#include "net_msg.h"
#include "netclient.h"
#include "test.h"

/* mp-: nothing a peer sends can make a reader go past the bytes it was
 * given (net_buf.h's netr_over stays 0) or crash: random bytes, every
 * message cut short at every length, lengths past the frame limit. */

static uint32_t g_rng = 12345;

static unsigned rnd(void)
{
    g_rng = g_rng * 1103515245u + 12345u;
    return g_rng >> 8;
}

/* Read p (n bytes) as whatever message its type byte says; true if it
 * was taken as good. */
static bool get_any(const uint8_t *p, int n)
{
    static union {
        NetHello hello;
        NetState state;
        NetCell cells[NET_EDIT_UP_MAX];
        NetChat chat;
        NetWelcome welcome;
        NetReject reject;
        NetRoster roster;
        NetAt at;
        NetBoxSlot box_slot;
        NetBox box;
        NetSlot inv[NET_INV_SLOTS];
        NetDrop drop;
        NetSign sign;
        NetHurt hurt;
        NetMob mob;
        NetPos pos;
        NetPlayers players;
        NetThings things;
        NetEdits edits;
        NetDim dim;
        NetMark mark;
        char text[NET_CHAT_MAX + 1];
    } u;
    uint32_t v;
    unsigned a, b;
    int32_t cx, cz;
    int k;

    switch (p[0]) {
    case NET_C_HELLO: return net_get_hello(p, n, &u.hello);
    case NET_C_STATE: return net_get_state(p, n, &u.state);
    case NET_C_EDIT: return net_get_edit(p, n, u.cells, &k);
    case NET_C_CHAT: case NET_S_CHAT: return net_get_chat(p, n, p[0], &u.chat);
    case NET_C_PONG: return net_get_u32(p, n, NET_C_PONG, &v);
    case NET_C_BOX_OPEN: return net_get_at(p, n, NET_C_BOX_OPEN, &u.at);
    case NET_C_BOX_SLOT: case NET_S_BOX_SLOT: return net_get_box_slot(p, n, p[0], &u.box_slot);
    case NET_C_HIT: return net_get_hit(p, n, &a);
    case NET_C_INV: return net_get_inv(p, n, u.inv);
    case NET_C_DROP: return net_get_drop(p, n, &u.drop);
    case NET_C_SIGN: case NET_S_SIGN: return net_get_sign(p, n, p[0], &u.sign);
    case NET_S_WELCOME: return net_get_welcome(p, n, &u.welcome);
    case NET_S_REJECT: return net_get_reject(p, n, &u.reject);
    case NET_S_ROSTER: return net_get_roster(p, n, &u.roster);
    case NET_S_PLAYERS: return net_get_players(p, n, &u.players);
    case NET_S_EDITS: return net_get_edits(p, n, &u.edits);
    case NET_S_FORGET: return net_get_forget(p, n, &cx, &cz);
    case NET_S_PING: return net_get_ping(p, n, &v, &a);
    case NET_S_KICK: return net_get_text(p, n, NET_S_KICK, u.text, NET_REASON_MAX);
    case NET_S_CREATURES: case NET_S_DROPS: return net_get_things(p, n, p[0], &u.things);
    case NET_S_TIME: return net_get_time(p, n, &v, &a, &b);
    case NET_S_BOX: return net_get_box(p, n, &u.box);
    case NET_S_GIVE: return net_get_give(p, n, u.inv);
    case NET_S_HURT: return net_get_hurt(p, n, &u.hurt);
    case NET_S_TELEPORT: return net_get_pos(p, n, NET_S_TELEPORT, &u.pos);
    case NET_C_DIM: case NET_S_DIM: return net_get_dim(p, n, p[0], &u.dim); /* und- */
    case NET_C_PVP: return net_get_pvp(p, n, &a); /* MP-1 */
    case NET_C_MARK: case NET_S_MARK: return net_get_mark(p, n, p[0], &u.mark); /* UI-1 */
    case NET_C_USE: case NET_C_TRADE: case NET_S_PET: case NET_S_TRADED: return net_get_mob(p, n, p[0], &u.mob);
    }
    return false;
}

/* One good frame of each kind, the frames end to end in buf; returns the
 * bytes used. */
static int good_frames(uint8_t *buf, int cap)
{
    NetW w;
    NetHello h;
    NetState s;
    NetCell c[3];
    NetWelcome wm;
    NetBox b;
    NetPEntry pe;
    NetTEntry te;
    NetCellEdit ce;
    NetChat ch;
    NetDim dm;
    NetMark mk;
    int st, i;

    netw_init(&w, buf, cap);
    memset(&h, 0, sizeof h);
    strcpy(h.name, "FUZZ");
    net_put_hello(&w, &h);
    memset(&s, 0, sizeof s);
    s.pos.y = 64 * NET_POS_ONE;
    net_put_state(&w, &s);
    memset(c, 0, sizeof c);
    net_put_edit(&w, c, 3);
    memset(&wm, 0, sizeof wm);
    wm.view = 4;
    wm.has_inv = 1;
    wm.dim = 1; /* und-: below */
    strcpy(wm.motd, "MOTD");
    net_put_welcome(&w, &wm);
    memset(&b, 0, sizeof b);
    net_put_box(&w, &b);
    memset(&ch, 0, sizeof ch);
    strcpy(ch.text, "HI ALL");
    net_put_chat(&w, NET_S_CHAT, &ch);
    net_put_ping(&w, 5, 6);
    net_put_time(&w, 100, 1, 50);
    net_put_text(&w, NET_S_KICK, "BYE", NET_REASON_MAX);
    memset(&pe, 0, sizeof pe);
    st = net_list_begin(&w, NET_S_PLAYERS, 1);
    pe.mask = NET_P_ABS | NET_P_LOOK | NET_P_FLAGS | NET_P_HELD;
    net_list_player(&w, &pe);
    pe.slot = 1;
    pe.mask = NET_P_POS | NET_P_HITS | NET_P_HEALTH;
    pe.d[0] = -3; /* und-: a short step */
    net_list_player(&w, &pe);
    pe.slot = 2;
    pe.d[0] = 300; /* and a long one */
    net_list_player(&w, &pe);
    net_list_end(&w, st, 3);
    memset(&te, 0, sizeof te);
    st = net_list_begin(&w, NET_S_DROPS, 1);
    te.mask = NET_T_NEW | NET_T_POS | NET_T_YAW | NET_T_FLAGS;
    net_list_thing(&w, &te);
    net_list_end(&w, st, 1);
    st = net_edits_begin(&w, 1, 2, 0);
    memset(&ce, 0, sizeof ce);
    for (i = 0; i < 5; i++)
        net_edits_add(&w, &ce);
    net_edits_end(&w, st, 5);
    memset(&dm, 0, sizeof dm);
    dm.dim = 1;
    dm.pos.y = 30 * NET_POS_ONE;
    net_put_dim(&w, NET_S_DIM, &dm);
    net_put_dim(&w, NET_C_DIM, &dm);
    net_put_pvp(&w, 3); /* MP-1 */
    memset(&mk, 0, sizeof mk); /* UI-1 */
    mk.index = 2, mk.flags = NET_MARK_LIVE | NET_MARK_SHARED, mk.color = 5, mk.x = -40, mk.z = 900;
    strcpy(mk.name, "HOME");
    strcpy(mk.owner, "ALICE");
    net_put_mark(&w, NET_C_MARK, &mk);
    net_put_mark(&w, NET_S_MARK, &mk);
    return w.err ? 0 : w.n;
}

static void test_cut_short(void)
{
    static uint8_t buf[8192];
    int used = good_frames(buf, sizeof buf), at = 0, frames = 0, good = 0, cut_bad = 0, cuts = 0;

    CHECK_EQ_INT(used > 0, 1);
    while (at + 2 <= used) {
        int len = buf[at] | (buf[at + 1] << 8), k;
        /* each frame read alone from its own copy, sized exactly */
        uint8_t *copy = malloc((size_t)len);

        memcpy(copy, buf + at + 2, (size_t)len);
        good += get_any(copy, len);
        for (k = 1; k < len; k++, cuts++)
            cut_bad += !get_any(copy, k);
        free(copy);
        frames++;
        at += 2 + len;
    }
    CHECK_EQ_INT(frames, 17);
    CHECK_EQ_INT(good, frames); /* every whole frame reads */
    CHECK_EQ_INT(cut_bad, cuts); /* and none cut short does */
    CHECK_EQ_INT((int)netr_over, 0);
}

static void test_random_bytes(void)
{
    static uint8_t buf[NET_FRAME_MAX + 64];
    int i, j, taken = 0;

    netr_over = 0;
    for (i = 0; i < 40000; i++) {
        int n = 1 + (int)(rnd() % (i < 30000 ? 64 : NET_FRAME_MAX));

        for (j = 0; j < n; j++)
            buf[j] = (uint8_t)rnd();
        buf[0] = (uint8_t)(1 + rnd() % (NET_S_LAST + 2));
        if (rnd() % 4 == 0) /* a believable count so the lists run on */
            buf[3 + rnd() % 3] = (uint8_t)(rnd() % 8);
        taken += get_any(buf, n);
    }
    CHECK_EQ_INT((int)netr_over, 0);
    CHECK_EQ_INT(taken > 0, 1); /* some random ones are good: the fuzz reached past the type byte */
}

static void test_frames(void)
{
    static NetRx rx;
    static uint8_t big[3 * NET_FRAME_MAX];
    const uint8_t *p;
    uint8_t two[4] = {2, 0, NET_C_BYE, 0};
    int i, n = 0, k;

    netrx_init(&rx);
    /* a frame a byte at a time */
    for (i = 0; i < 4; i++) {
        CHECK_EQ_INT(netrx_frame(&rx, &p), 0);
        netrx_push(&rx, two + i, 1);
    }
    CHECK_EQ_INT(netrx_frame(&rx, &p), 2);
    CHECK_EQ_INT(p[0], NET_C_BYE);
    netrx_pop(&rx);
    CHECK_EQ_INT(netrx_frame(&rx, &p), 0);

    /* many full-size frames in one push: taken a piece at a time */
    for (i = 0; i < 3; i++) {
        big[n] = (uint8_t)(NET_FRAME_MAX - 2);
        big[n + 1] = (uint8_t)((NET_FRAME_MAX - 2) >> 8);
        memset(big + n + 2, i + 1, NET_FRAME_MAX - 2);
        n += NET_FRAME_MAX;
    }
    k = 0;
    i = 0;
    while (k < n) {
        int len;

        k += netrx_push(&rx, big + k, n - k);
        while ((len = netrx_frame(&rx, &p)) > 0) {
            CHECK_EQ_INT(len, NET_FRAME_MAX - 2);
            CHECK_EQ_INT(p[len - 1], i + 1);
            netrx_pop(&rx);
            i++;
        }
    }
    CHECK_EQ_INT(i, 3);

    /* a length of 0 or past the limit closes the stream */
    netrx_init(&rx);
    two[0] = 0;
    two[1] = 0;
    netrx_push(&rx, two, 2);
    CHECK_EQ_INT(netrx_frame(&rx, &p), -1);
    netrx_init(&rx);
    two[0] = (uint8_t)((NET_FRAME_MAX + 1) & 255);
    two[1] = (uint8_t)((NET_FRAME_MAX + 1) >> 8);
    netrx_push(&rx, two, 2);
    CHECK_EQ_INT(netrx_frame(&rx, &p), -1);
    CHECK_EQ_INT(rx.bad, 1);
}

/* A client fed a stream of garbage: it gives up, never crashes. */
static void test_client_garbage(void)
{
    static NetClient nc;
    static uint8_t junk[20000];
    uint8_t id[NET_ID_BYTES] = {1}, outfit[NET_OUTFIT] = {0};
    int round, j, broke = 0;

    netr_over = 0;
    for (round = 0; round < 40; round++) {
        netclient_init(&nc, id, "G", outfit);
        netclient_start(&nc);
        for (j = 0; j < (int)sizeof junk; j++)
            junk[j] = (uint8_t)rnd();
        for (j = 0; j + 2 < (int)sizeof junk; j += 2 + (int)(rnd() % 200)) {
            junk[j] = (uint8_t)(1 + rnd() % 180); /* believable lengths */
            junk[j + 1] = 0;
            junk[j + 2] = (uint8_t)(NET_S_WELCOME + rnd() % 20);
        }
        broke += !netclient_feed(&nc, junk, sizeof junk);
        netclient_tick(&nc, 0.1f);
        netclient_free(&nc);
    }
    CHECK_EQ_INT(broke, 40);
    CHECK_EQ_INT((int)netr_over, 0);
}

/* mp-: a step that fits a byte each way goes as 3 bytes, not 6, and
 * reads back as NET_T_POS; a longer one keeps the i16s. */
static int step_frame(int dx, int dy, int dz, NetThings *m)
{
    static uint8_t buf[256];
    NetTEntry te;
    NetW w;
    int st;

    memset(&te, 0, sizeof te);
    te.id = 9;
    te.mask = NET_T_POS | NET_T_YAW;
    te.d[0] = (int16_t)dx;
    te.d[1] = (int16_t)dy;
    te.d[2] = (int16_t)dz;
    te.yaw = 77;
    netw_init(&w, buf, sizeof buf);
    st = net_list_begin(&w, NET_S_CREATURES, 3);
    net_list_thing(&w, &te);
    net_list_end(&w, st, 1);
    if (!net_get_things(buf + 2, buf[0] | (buf[1] << 8), NET_S_CREATURES, m) || m->n != 1)
        return -1;
    return w.n;
}

static void test_step(void)
{
    static NetThings m;
    int small = step_frame(-128, 127, 5, &m), big;

    CHECK_EQ_INT(m.e[0].mask, NET_T_POS | NET_T_YAW);
    CHECK_EQ_INT(m.e[0].d[0] == -128 && m.e[0].d[1] == 127 && m.e[0].d[2] == 5 && m.e[0].yaw == 77, 1);
    big = step_frame(3, 128, -1, &m);
    CHECK_EQ_INT(big - small, 3);
    CHECK_EQ_INT(m.e[0].mask == (NET_T_POS | NET_T_YAW) && m.e[0].d[1] == 128 && m.e[0].d[2] == -1, 1);
    CHECK_EQ_INT(step_frame(-129, 0, 0, &m) == big && m.e[0].d[0] == -129, 1);
}

void test_net_fuzz(void)
{
    netr_over = 0;
    test_step();
    test_net_dim(); /* und-: test_net_dim.c */
    test_cut_short();
    test_random_bytes();
    test_frames();
    test_client_garbage();
}
