#include <string.h>

#include "chunk.h"
#include "chunk_state.h"
#include "net_list.h"
#include "netclient.h"
#include "test.h"

/* mp-: the client core takes what a server says and keeps it right
 * (netclient.h): joining, the other players and their steps, edits kept
 * per chunk and handed out, ping answered, kick, sending its state. */

static NetClient g_nc;
static uint8_t g_buf[16384];

static void feed(NetW *w)
{
    CHECK_EQ_INT(netclient_feed(&g_nc, w->p, w->n), 1);
    netw_init(w, g_buf, sizeof g_buf);
}

static void join(void)
{
    uint8_t id[NET_ID_BYTES] = {9, 8, 7}, outfit[NET_OUTFIT] = {1, 2, 3, 4, 5, 6, 7};
    const uint8_t *out;
    NetHello h;
    NetWelcome wm;
    NetW w;
    int n;

    netclient_init(&g_nc, id, "tester one", outfit);
    netclient_start(&g_nc);
    n = netclient_out(&g_nc, &out);
    CHECK_EQ_INT(net_get_hello(out + 2, n - 2, &h), 1);
    CHECK_EQ_INT(strcmp(h.name, "TESTER ONE"), 0);
    CHECK_EQ_INT(h.magic == NET_MAGIC && h.version == NET_VERSION && h.id[2] == 7, 1);
    netclient_sent(&g_nc, n);
    CHECK_EQ_INT(g_nc.phase, NETC_JOINING);

    memset(&wm, 0, sizeof wm);
    wm.slot = 3;
    strcpy(wm.name, "TESTER ONE");
    wm.seed = 77;
    wm.view = 6;
    wm.daytime = 1234;
    netw_init(&w, g_buf, sizeof g_buf);
    net_put_welcome(&w, &wm);
    feed(&w);
    CHECK_EQ_INT(g_nc.phase, NETC_PLAYING);
    CHECK_EQ_INT((int)g_nc.welcome.seed, 77);
}

static void test_players(void)
{
    NetPEntry e;
    NetRoster r;
    NetEvent ev;
    NetPose pose;
    NetW w;
    int s;

    memset(&r, 0, sizeof r);
    r.slot = 5;
    r.present = 1;
    strcpy(r.name, "BOT");
    netw_init(&w, g_buf, sizeof g_buf);
    net_put_roster(&w, &r);
    feed(&w);
    CHECK_EQ_INT(netclient_event(&g_nc, &ev), 1); /* the welcome */
    CHECK_EQ_INT(ev.type, NETC_EV_WELCOME);
    CHECK_EQ_INT(netclient_event(&g_nc, &ev), 1);
    CHECK_EQ_INT(ev.type == NETC_EV_ROSTER && ev.slot == 5, 1);
    CHECK_EQ_INT(netclient_remote_pose(&g_nc, 5, &pose), 0); /* not seen yet */

    memset(&e, 0, sizeof e);
    e.slot = 5;
    e.mask = NET_P_ABS | NET_P_LOOK | NET_P_FLAGS;
    e.abs.x = 10 * NET_POS_ONE;
    e.abs.y = 64 * NET_POS_ONE;
    e.abs.z = -3 * NET_POS_ONE;
    e.yaw = 64;
    e.flags = NET_F_WALK;
    s = net_list_begin(&w, NET_S_PLAYERS, 1);
    net_list_player(&w, &e);
    net_list_end(&w, s, 1);
    feed(&w);
    CHECK_EQ_INT(netclient_remote_pose(&g_nc, 5, &pose), 1);
    CHECK_NEAR(pose.x, 10.0, 0.001); /* first sight: no gliding in */
    CHECK_NEAR(pose.yaw, 1.5707963, 0.001);
    CHECK_EQ_INT(g_nc.remote[5].flags, NET_F_WALK);

    /* a step of one block: glides there over NETC_LERP */
    e.mask = NET_P_POS;
    e.d[0] = NET_POS_ONE;
    e.d[1] = 0;
    e.d[2] = 0;
    s = net_list_begin(&w, NET_S_PLAYERS, 2);
    net_list_player(&w, &e);
    net_list_end(&w, s, 1);
    feed(&w);
    netclient_remote_pose(&g_nc, 5, &pose);
    CHECK_NEAR(pose.x, 10.0, 0.001);
    netclient_tick(&g_nc, NETC_LERP / 2);
    netclient_remote_pose(&g_nc, 5, &pose);
    CHECK_NEAR(pose.x, 10.5, 0.01);
    netclient_tick(&g_nc, NETC_LERP);
    netclient_remote_pose(&g_nc, 5, &pose);
    CHECK_NEAR(pose.x, 11.0, 0.001);

    /* gone out of range */
    e.mask = NET_P_GONE;
    s = net_list_begin(&w, NET_S_PLAYERS, 3);
    net_list_player(&w, &e);
    net_list_end(&w, s, 1);
    feed(&w);
    CHECK_EQ_INT(netclient_remote_pose(&g_nc, 5, &pose), 0);
}

static void test_edits(void)
{
    static Chunk c;
    const NetCellEdit *list;
    NetCellEdit ce;
    NetEvent ev;
    NetW w;
    int s, i;

    while (netclient_event(&g_nc, &ev))
        ;
    netw_init(&w, g_buf, sizeof g_buf);
    s = net_edits_begin(&w, 2, -1, NET_E_CLEAR);
    for (i = 0; i < 300; i++) {
        ce.cell = (uint16_t)net_cell(i % 16, 40 + i / 16, 3);
        ce.block = 1;
        ce.state = 0;
        net_edits_add(&w, &ce);
    }
    net_edits_end(&w, s, 300);
    feed(&w);
    CHECK_EQ_INT(netclient_event(&g_nc, &ev), 1);
    CHECK_EQ_INT(ev.type == NETC_EV_CHUNK && ev.x == 2 && ev.z == -1, 1);
    CHECK_EQ_INT(netclient_chunk_edits(&g_nc, 2, -1, &list), 300);

    /* a live edit: one event, and kept (the same cell again replaces it) */
    s = net_edits_begin(&w, 2, -1, 0);
    ce.cell = (uint16_t)net_cell(5, 41, 3);
    ce.block = 0;
    ce.state = 2;
    net_edits_add(&w, &ce);
    net_edits_end(&w, s, 1);
    feed(&w);
    CHECK_EQ_INT(netclient_event(&g_nc, &ev), 1);
    CHECK_EQ_INT(ev.type == NETC_EV_EDIT && ev.x == 2 * 16 + 5 && ev.y == 41 && ev.z == -16 + 3, 1);
    CHECK_EQ_INT(netclient_chunk_edits(&g_nc, 2, -1, &list), 300);
    for (i = 1; i < 300; i++)
        if (list[i - 1].cell >= list[i].cell)
            break;
    CHECK_EQ_INT(i, 300); /* kept in cell order */

    chunk_clear(&c);
    CHECK_EQ_INT(netclient_apply(&g_nc, &c, 2, -1), 300);
    CHECK_EQ_INT(chunk_get(&c, 4, 41, 3), 1);
    CHECK_EQ_INT(chunk_get(&c, 5, 41, 3), 0);
    CHECK_EQ_INT(chunk_get(&c, 0, 40, 4), 0);

    /* forgotten when out of range */
    netw_init(&w, g_buf, sizeof g_buf);
    net_put_forget(&w, 2, -1);
    feed(&w);
    CHECK_EQ_INT(netclient_chunk_edits(&g_nc, 2, -1, &list), 0);
    CHECK_EQ_INT(g_nc.chunk_count, 0);
}

/* Many chunks in and out of the hash: every one still found. */
static void test_chunk_hash(void)
{
    int i, found = 0;

    for (i = 0; i < 300; i++)
        netclient_chunk_find(&g_nc, i * 7 - 1000, -i * 3, true);
    for (i = 0; i < 300; i += 2)
        netclient_chunk_forget(&g_nc, i * 7 - 1000, -i * 3);
    for (i = 1; i < 300; i += 2)
        found += netclient_chunk_find(&g_nc, i * 7 - 1000, -i * 3, false) != NULL;
    CHECK_EQ_INT(found, 150);
    CHECK_EQ_INT(g_nc.chunk_count, 150);
    for (i = 1; i < 300; i += 2)
        netclient_chunk_forget(&g_nc, i * 7 - 1000, -i * 3);
    CHECK_EQ_INT(g_nc.chunk_count, 0);
}

static void test_sending(void)
{
    const uint8_t *out;
    NetState st, got;
    uint32_t token = 0;
    NetW w;
    NetEvent ev;
    int n;

    netclient_sent(&g_nc, netclient_out(&g_nc, &out));
    /* ping: a pong straight back with the same token */
    netw_init(&w, g_buf, sizeof g_buf);
    net_put_ping(&w, 4242, 55);
    feed(&w);
    n = netclient_out(&g_nc, &out);
    CHECK_EQ_INT(net_get_u32(out + 2, n - 2, NET_C_PONG, &token), 1);
    CHECK_EQ_INT((int)token, 4242);
    CHECK_EQ_INT((int)g_nc.rtt_ms, 55);
    netclient_sent(&g_nc, n);

    /* state: at most 10 a second, nothing when standing still */
    memset(&st, 0, sizeof st);
    st.pos.y = 64 * NET_POS_ONE;
    netclient_set_state(&g_nc, &st);
    g_nc.state_clock = 0.0f;
    netclient_tick(&g_nc, 0.05f);
    CHECK_EQ_INT(netclient_out(&g_nc, &out), 0);
    netclient_tick(&g_nc, 0.06f);
    n = netclient_out(&g_nc, &out);
    CHECK_EQ_INT(net_get_state(out + 2, n - 2, &got), 1);
    CHECK_EQ_INT(got.seq, 1);
    netclient_sent(&g_nc, n);
    netclient_set_state(&g_nc, &st);
    netclient_tick(&g_nc, 0.2f);
    CHECK_EQ_INT(netclient_out(&g_nc, &out), 0);
    st.pos.x += 3;
    netclient_set_state(&g_nc, &st);
    netclient_tick(&g_nc, 0.2f);
    n = netclient_out(&g_nc, &out);
    CHECK_EQ_INT(net_get_state(out + 2, n - 2, &got), 1);
    CHECK_EQ_INT(got.seq == 2 && got.pos.x == 3, 1);
    netclient_sent(&g_nc, n);

    /* kicked: told why, and closed */
    netw_init(&w, g_buf, sizeof g_buf);
    net_put_text(&w, NET_S_KICK, "BE NICE", NET_REASON_MAX);
    feed(&w);
    ev.type = 0;
    while (netclient_event(&g_nc, &ev) && ev.type != NETC_EV_KICKED)
        ;
    CHECK_EQ_INT(ev.type, NETC_EV_KICKED);
    CHECK_EQ_INT(strcmp(ev.text, "BE NICE"), 0);
    CHECK_EQ_INT(g_nc.phase, NETC_CLOSED);
}

/* Gliding lasts the real time between the last two updates, held to
 * NETC_LERP .. NETC_LERP_MAX. */
static void test_lerp_gap(void)
{
    NetLerp l;
    NetPose p;

    memset(&l, 0, sizeof l);
    netclient_lerp_to(&l, 0.0f, 0, 0, 0, 0, true);
    netclient_lerp_to(&l, 0.2f, 1, 0, 0, 0, false); /* 0.2 s gap */
    netclient_lerp_at(&l, 0.3f, &p);
    CHECK_NEAR(p.x, 0.5, 0.01); /* half way, not there after 0.1 s */
    netclient_lerp_at(&l, 0.4f, &p);
    CHECK_NEAR(p.x, 1.0, 0.001);
    netclient_lerp_to(&l, 1.2f, 2, 0, 0, 0, false); /* 1 s gap: 0.25 */
    netclient_lerp_at(&l, 1.325f, &p);
    CHECK_NEAR(p.x, 1.5, 0.01);
    netclient_lerp_to(&l, 1.23f, 3, 0, 0, 0, false); /* 0.03 s gap: 0.1 */
    netclient_lerp_at(&l, 1.28f, &p); /* from 1.12, where it was drawn */
    CHECK_NEAR(p.x, 2.06, 0.01);
    netclient_lerp_at(&l, 1.33f, &p);
    CHECK_NEAR(p.x, 3.0, 0.001);
}

/* A block this game does not know (from a newer server) is refused, not
 * looked up past the block tables; the last known one is taken. */
static void test_unknown_block(void)
{
    static uint8_t buf[256];
    static NetEdits ed;
    int ids[3] = { BLOCK_COUNT - 1, BLOCK_COUNT, 255 }, k;

    for (k = 0; k < 3; k++) {
        NetCellEdit ce = { 5, (uint8_t)ids[k], 0 };
        NetW w;
        int s;

        netw_init(&w, buf, sizeof buf);
        s = net_edits_begin(&w, 0, 0, 0);
        net_edits_add(&w, &ce);
        CHECK_EQ_INT(net_edits_end(&w, s, 1), 1);
        CHECK_EQ_INT(net_get_edits(buf + 2, w.n - 2, &ed), k == 0 || BLOCK_COUNT == 256); /* WORLD-3: every byte is a block */
    }
}

void test_netclient(void)
{
    test_lerp_gap();
    join();
    test_players();
    test_edits();
    test_chunk_hash();
    test_unknown_block();
    test_sending();
    netclient_free(&g_nc);
}
