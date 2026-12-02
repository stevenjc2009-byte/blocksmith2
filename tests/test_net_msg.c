#include <string.h>

#include "item.h"
#include "net_list.h"
#include "net_msg.h"
#include "test.h"

/* mp-: every multiplayer message goes out and comes back the same
 * (net_msg.h, net_list.h). */

static uint8_t g_buf[8192];

/* The payload of the one frame w holds: its length, *p set. */
static int payload(const NetW *w, const uint8_t **p)
{
    *p = w->p + 2;
    return w->n >= 2 ? w->p[0] | (w->p[1] << 8) : 0;
}

static void test_small_msgs(void)
{
    NetW w;
    const uint8_t *p;
    int n;
    uint32_t v = 0;
    unsigned rtt = 0;
    char text[64];

    netw_init(&w, g_buf, sizeof g_buf);
    CHECK_EQ_INT(net_put_u32(&w, NET_C_PONG, 0xDEADBEEFu), 1);
    n = payload(&w, &p);
    CHECK_EQ_INT(n, 5);
    CHECK_EQ_INT(w.n, 7);
    CHECK_EQ_INT(net_get_u32(p, n, NET_C_PONG, &v), 1);
    CHECK_EQ_INT(v == 0xDEADBEEFu, 1);
    CHECK_EQ_INT(net_get_u32(p, n, NET_C_HIT, &v), 0); /* the type is checked */

    netw_init(&w, g_buf, sizeof g_buf);
    net_put_ping(&w, 77, 123);
    n = payload(&w, &p);
    CHECK_EQ_INT(net_get_ping(p, n, &v, &rtt), 1);
    CHECK_EQ_INT((int)v, 77);
    CHECK_EQ_INT((int)rtt, 123);

    netw_init(&w, g_buf, sizeof g_buf);
    net_put_text(&w, NET_S_KICK, "GO HOME", NET_REASON_MAX);
    n = payload(&w, &p);
    CHECK_EQ_INT(net_get_text(p, n, NET_S_KICK, text, NET_REASON_MAX), 1);
    CHECK_EQ_INT(strcmp(text, "GO HOME"), 0);
    CHECK_EQ_INT(net_get_text(p, n, NET_S_KICK, text, 3), 0); /* longer than allowed */
}

static void test_hello_state(void)
{
    NetHello h, h2;
    NetState s, s2;
    NetW w;
    const uint8_t *p;
    int n, i;

    memset(&h, 0, sizeof h);
    h.magic = NET_MAGIC;
    h.version = NET_VERSION;
    for (i = 0; i < NET_ID_BYTES; i++)
        h.id[i] = (uint8_t)(i * 37 + 1);
    strcpy(h.name, "STEVE-2");
    for (i = 0; i < NET_OUTFIT; i++)
        h.outfit[i] = (uint8_t)i;
    netw_init(&w, g_buf, sizeof g_buf);
    CHECK_EQ_INT(net_put_hello(&w, &h), 1);
    n = payload(&w, &p);
    CHECK_EQ_INT(net_get_hello(p, n, &h2), 1);
    CHECK_EQ_INT(memcmp(&h, &h2, sizeof h), 0);

    memset(&s, 0, sizeof s);
    s.seq = 65535;
    s.pos.x = -123456;
    s.pos.y = 70 * NET_POS_ONE + 5;
    s.pos.z = 999999;
    s.yaw = 200;
    s.pitch = -100;
    s.flags = NET_F_WALK | NET_F_SNEAK;
    s.hits = 9;
    s.held = 300;
    s.health = 17;
    netw_init(&w, g_buf, sizeof g_buf);
    net_put_state(&w, &s);
    n = payload(&w, &p);
    CHECK_EQ_INT(net_get_state(p, n, &s2), 1);
    CHECK_EQ_INT(memcmp(&s, &s2, sizeof s), 0);
    /* a height far out of the world is turned away */
    s.pos.y = 5000 * NET_POS_ONE;
    netw_init(&w, g_buf, sizeof g_buf);
    net_put_state(&w, &s);
    n = payload(&w, &p);
    CHECK_EQ_INT(net_get_state(p, n, &s2), 0);
}

static void test_edit_welcome(void)
{
    NetCell c[NET_EDIT_UP_MAX], c2[NET_EDIT_UP_MAX];
    NetWelcome m, m2;
    NetW w;
    const uint8_t *p;
    int n, i, k = 0;

    memset(c, 0, sizeof c);
    for (i = 0; i < NET_EDIT_UP_MAX; i++) {
        c[i].x = i * 1000 - 5;
        c[i].y = (uint8_t)(i * 4);
        c[i].z = -i;
        c[i].block = (uint8_t)i;
        c[i].state = (uint8_t)(i * 7);
    }
    netw_init(&w, g_buf, sizeof g_buf);
    CHECK_EQ_INT(net_put_edit(&w, c, NET_EDIT_UP_MAX), 1);
    n = payload(&w, &p);
    CHECK_EQ_INT(net_get_edit(p, n, c2, &k), 1);
    CHECK_EQ_INT(k, NET_EDIT_UP_MAX);
    for (i = 0; i < NET_EDIT_UP_MAX; i++)
        if (c[i].x != c2[i].x || c[i].y != c2[i].y || c[i].z != c2[i].z || c[i].block != c2[i].block ||
            c[i].state != c2[i].state)
            break;
    CHECK_EQ_INT(i, NET_EDIT_UP_MAX);
    netw_init(&w, g_buf, sizeof g_buf);
    CHECK_EQ_INT(net_put_edit(&w, c, NET_EDIT_UP_MAX + 1), 0); /* too many */

    memset(&m, 0, sizeof m);
    m.slot = 31;
    strcpy(m.name, "ALEX");
    m.seed = 2026;
    m.mode = 1;
    m.death = 2;
    m.view = 7;
    m.daytime = 40000;
    m.raining = 1;
    m.strength = 200;
    m.pos.x = 5 * NET_POS_ONE;
    m.pos.y = 80 * NET_POS_ONE;
    m.pos.z = -9 * NET_POS_ONE;
    m.yaw = 64;
    m.gen_crc = 0x12345678u;
    m.has_inv = 1;
    for (i = 0; i < NET_INV_SLOTS; i++) {
        m.inv[i].id = (uint16_t)(i ? i + 250 : 0);
        m.inv[i].count = (uint16_t)(i ? i : 0);
    }
    strcpy(m.motd, "HELLO THERE");
    netw_init(&w, g_buf, sizeof g_buf);
    CHECK_EQ_INT(net_put_welcome(&w, &m), 1);
    n = payload(&w, &p);
    CHECK_EQ_INT(net_get_welcome(p, n, &m2), 1);
    CHECK_EQ_INT(memcmp(&m, &m2, sizeof m), 0);
    m.slot = NET_SLOTS; /* no such slot */
    netw_init(&w, g_buf, sizeof g_buf);
    net_put_welcome(&w, &m);
    n = payload(&w, &p);
    CHECK_EQ_INT(net_get_welcome(p, n, &m2), 0);
}

static void test_box_msgs(void)
{
    NetBox b, b2;
    NetBoxSlot s, s2;
    NetSign g, g2;
    NetDrop d, d2;
    NetHurt h, h2;
    NetRoster r, r2;
    NetSlot inv[NET_INV_SLOTS], inv2[NET_INV_SLOTS], one, one2;
    NetW w;
    const uint8_t *p;
    unsigned hit = 0;
    int32_t cx = 0, cz = 0;
    int n, i;

    memset(&b, 0, sizeof b);
    b.at.x = -77;
    b.at.y = 64;
    b.at.z = 12;
    for (i = 0; i < NET_BOX_SLOTS; i++) {
        b.slot[i].id = (uint16_t)(i % 3 ? 4 : 0);
        b.slot[i].count = (uint16_t)(i % 3 ? i : 0);
    }
    b.burn = 100;
    b.burn_max = 1600;
    b.cook = 50;
    netw_init(&w, g_buf, sizeof g_buf);
    net_put_box(&w, &b);
    n = payload(&w, &p);
    CHECK_EQ_INT(net_get_box(p, n, &b2), 1);
    CHECK_EQ_INT(memcmp(&b.slot, &b2.slot, sizeof b.slot), 0);
    CHECK_EQ_INT(b2.at.x == -77 && b2.at.y == 64 && b2.at.z == 12 && b2.cook == 50, 1);

    memset(&s, 0, sizeof s);
    s.at = b.at;
    s.slot = 26;
    s.item.id = 260;
    s.item.count = 1500; /* a tool's uses left */
    netw_init(&w, g_buf, sizeof g_buf);
    net_put_box_slot(&w, NET_C_BOX_SLOT, &s);
    n = payload(&w, &p);
    CHECK_EQ_INT(net_get_box_slot(p, n, NET_C_BOX_SLOT, &s2), 1);
    CHECK_EQ_INT(s2.slot == 26 && s2.item.id == 260 && s2.item.count == 1500, 1);
    s.slot = NET_BOX_SLOTS;
    netw_init(&w, g_buf, sizeof g_buf);
    net_put_box_slot(&w, NET_C_BOX_SLOT, &s);
    n = payload(&w, &p);
    CHECK_EQ_INT(net_get_box_slot(p, n, NET_C_BOX_SLOT, &s2), 0);

    memset(&g, 0, sizeof g);
    g.at = b.at;
    strcpy(g.text, "KEEP OUT");
    netw_init(&w, g_buf, sizeof g_buf);
    net_put_sign(&w, NET_S_SIGN, &g);
    n = payload(&w, &p);
    CHECK_EQ_INT(net_get_sign(p, n, NET_S_SIGN, &g2), 1);
    CHECK_EQ_INT(strcmp(g2.text, "KEEP OUT"), 0);

    memset(&d, 0, sizeof d);
    d.item = 5;
    d.count = 3;
    d.pos.y = 64 * NET_POS_ONE;
    netw_init(&w, g_buf, sizeof g_buf);
    net_put_drop(&w, &d);
    n = payload(&w, &p);
    CHECK_EQ_INT(net_get_drop(p, n, &d2), 1);
    CHECK_EQ_INT(d2.item == 5 && d2.count == 3 && d2.pos.y == d.pos.y, 1);
    { /* mp-: a drop's count is a byte; no slot holds more (a tool's uses
       * too, tool.h), so a dying player's spill (game_net_spill) loses none */
        int id, most = 0;

        for (id = 1; id <= NET_ITEM_MAX; id++)
            most = item_count_max(id) > most ? item_count_max(id) : most;
        CHECK_EQ_INT(most <= 255, 1);
    }

    h.damage = 3;
    h.kx = -20;
    h.kz = 7;
    netw_init(&w, g_buf, sizeof g_buf);
    net_put_hurt(&w, &h);
    n = payload(&w, &p);
    CHECK_EQ_INT(net_get_hurt(p, n, &h2), 1);
    CHECK_EQ_INT(h2.damage == 3 && h2.kx == -20 && h2.kz == 7, 1);

    memset(&r, 0, sizeof r);
    r.slot = 4;
    r.present = 1;
    strcpy(r.name, "BOB");
    r.outfit[6] = 9;
    netw_init(&w, g_buf, sizeof g_buf);
    net_put_roster(&w, &r);
    n = payload(&w, &p);
    CHECK_EQ_INT(net_get_roster(p, n, &r2), 1);
    CHECK_EQ_INT(memcmp(&r, &r2, sizeof r), 0);

    memset(inv, 0, sizeof inv);
    inv[0].id = 3;
    inv[0].count = 64;
    inv[35].id = 900;
    inv[35].count = 1;
    netw_init(&w, g_buf, sizeof g_buf);
    net_put_inv(&w, inv);
    n = payload(&w, &p);
    CHECK_EQ_INT(net_get_inv(p, n, inv2), 1);
    CHECK_EQ_INT(memcmp(inv, inv2, sizeof inv), 0);

    one.id = 0;
    one.count = 0;
    netw_init(&w, g_buf, sizeof g_buf);
    net_put_give(&w, &one);
    n = payload(&w, &p);
    CHECK_EQ_INT(net_get_give(p, n, &one2), 0); /* giving nothing is wrong */

    netw_init(&w, g_buf, sizeof g_buf);
    net_put_hit(&w, 511);
    n = payload(&w, &p);
    CHECK_EQ_INT(net_get_hit(p, n, &hit), 1);
    CHECK_EQ_INT((int)hit, 511);

    netw_init(&w, g_buf, sizeof g_buf);
    net_put_forget(&w, -3, 400);
    n = payload(&w, &p);
    CHECK_EQ_INT(net_get_forget(p, n, &cx, &cz), 1);
    CHECK_EQ_INT(cx == -3 && cz == 400, 1);
}

static void test_lists(void)
{
    static NetPlayers pl;
    static NetThings th;
    static NetEdits ed;
    NetPEntry pe;
    NetTEntry te;
    NetCellEdit ce;
    NetW w;
    const uint8_t *p;
    int n, s, i;

    memset(&pe, 0, sizeof pe);
    netw_init(&w, g_buf, sizeof g_buf);
    s = net_list_begin(&w, NET_S_PLAYERS, 99);
    pe.slot = 2;
    pe.mask = NET_P_ABS | NET_P_LOOK | NET_P_HELD;
    pe.abs.x = 100;
    pe.abs.y = 2000;
    pe.abs.z = -100;
    pe.yaw = 10;
    pe.pitch = -5;
    pe.held = 260;
    net_list_player(&w, &pe);
    pe.slot = 3;
    pe.mask = NET_P_POS | NET_P_FLAGS | NET_P_HITS | NET_P_HEALTH;
    pe.d[0] = -4;
    pe.d[1] = 0;
    pe.d[2] = 7;
    pe.flags = NET_F_WALK;
    pe.hits = 3;
    pe.health = 20;
    net_list_player(&w, &pe);
    pe.slot = 5;
    pe.mask = NET_P_GONE;
    net_list_player(&w, &pe);
    CHECK_EQ_INT(net_list_end(&w, s, 3), 1);
    n = payload(&w, &p);
    CHECK_EQ_INT(net_get_players(p, n, &pl), 1);
    CHECK_EQ_INT(pl.n, 3);
    CHECK_EQ_INT(pl.tick, 99);
    CHECK_EQ_INT(pl.e[0].abs.y == 2000 && pl.e[0].pitch == -5 && pl.e[0].held == 260, 1);
    CHECK_EQ_INT(pl.e[1].d[0] == -4 && pl.e[1].d[2] == 7 && pl.e[1].hits == 3, 1);
    CHECK_EQ_INT(pl.e[2].mask, NET_P_GONE);

    memset(&te, 0, sizeof te);
    netw_init(&w, g_buf, sizeof g_buf);
    s = net_list_begin(&w, NET_S_CREATURES, 7);
    te.id = 400;
    te.mask = NET_T_NEW | NET_T_YAW;
    te.kind = 3;
    te.count = 1;
    te.abs.x = -50;
    te.yaw = 128;
    net_list_thing(&w, &te);
    CHECK_EQ_INT(net_list_end(&w, s, 1), 1);
    n = payload(&w, &p);
    CHECK_EQ_INT(net_get_things(p, n, NET_S_CREATURES, &th), 1);
    CHECK_EQ_INT(th.n == 1 && th.e[0].id == 400 && th.e[0].kind == 3 && th.e[0].abs.x == -50, 1);
    CHECK_EQ_INT(net_get_things(p, n, NET_S_DROPS, &th), 0); /* the type is checked */

    /* a full edits list fits a frame */
    netw_init(&w, g_buf, sizeof g_buf);
    s = net_edits_begin(&w, -7, 12, NET_E_CLEAR);
    for (i = 0; i < NET_EDIT_DOWN_MAX; i++) {
        CHECK_EQ_INT(net_list_room(&w, s, NET_E_ENTRY), 1);
        ce.cell = (uint16_t)(i * 31);
        ce.block = (uint8_t)(i & 63);
        ce.state = (uint8_t)(i & 3);
        net_edits_add(&w, &ce);
    }
    CHECK_EQ_INT(net_edits_end(&w, s, NET_EDIT_DOWN_MAX), 1);
    n = payload(&w, &p);
    CHECK_EQ_INT(n <= NET_FRAME_MAX, 1);
    CHECK_EQ_INT(net_get_edits(p, n, &ed), 1);
    CHECK_EQ_INT(ed.n == NET_EDIT_DOWN_MAX && ed.cx == -7 && ed.cz == 12 && ed.flags == NET_E_CLEAR, 1);
    CHECK_EQ_INT(ed.e[999].cell == 999 * 31 && ed.e[999].block == (999 & 63), 1);

    for (i = 0; i < NET_CELLS; i += 997) {
        int lx, y, lz;

        net_uncell(i, &lx, &y, &lz);
        CHECK_EQ_INT(net_cell(lx, y, lz), i);
    }
}

static void test_fixed(void)
{
    CHECK_EQ_INT(net_fix(1.0f), NET_POS_ONE);
    CHECK_NEAR(net_unfix(net_fix(-12.34f)), -12.34, 0.5 / NET_POS_ONE);
    CHECK_EQ_INT(net_yaw(0.0f), 0);
    CHECK_EQ_INT(net_yaw(3.1415927f), 128);
    CHECK_EQ_INT(net_yaw(-1.5707963f), 192);
    CHECK_NEAR(net_unyaw(64), 1.5707963, 0.001);
    CHECK_EQ_INT(net_pitch(1.5707963f), 127);
    CHECK_EQ_INT(net_pitch(-9.0f), -127); /* past straight down: held there */
    CHECK_NEAR(net_unpitch(net_pitch(0.5f)), 0.5, 0.01);
}

void test_net_msg(void)
{
    test_small_msgs();
    test_hello_state();
    test_edit_welcome();
    test_box_msgs();
    test_lists();
    test_fixed();
}
