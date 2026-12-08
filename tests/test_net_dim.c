#include <string.h>

#include "dim.h"
#include "net_frame.h"
#include "net_list.h"
#include "net_msg.h"
#include "test.h"

/* und-: the new fields' readers (row-9 underworld on a server): the
 * player's short step, S_DIM and C_DIM, and the welcome's world. Called
 * from test_net_fuzz() (whose frames hold them too). */

/* und-: a player's step that fits a byte each way goes as 3 bytes (the
 * slot byte's top bit says so) and reads back signed, as NET_P_POS with
 * the slot alone; a longer one keeps the i16s. The bit with no NET_P_POS
 * is refused. */
static int pstep_frame(int dx, int dy, int dz, NetPlayers *m)
{
    static uint8_t buf[256];
    NetPEntry pe;
    NetW w;
    int st;

    memset(&pe, 0, sizeof pe);
    pe.slot = 31;
    pe.mask = NET_P_POS | NET_P_HITS;
    pe.d[0] = (int16_t)dx;
    pe.d[1] = (int16_t)dy;
    pe.d[2] = (int16_t)dz;
    pe.hits = 66;
    netw_init(&w, buf, sizeof buf);
    st = net_list_begin(&w, NET_S_PLAYERS, 3);
    net_list_player(&w, &pe);
    net_list_end(&w, st, 1);
    if (!net_get_players(buf + 2, buf[0] | (buf[1] << 8), m) || m->n != 1)
        return -1;
    return w.n;
}

static void test_player_step(void)
{
    static NetPlayers m;
    static uint8_t buf[64];
    int small = pstep_frame(-128, 127, -5, &m), big, k;
    NetW w;

    CHECK_EQ_INT(m.e[0].slot, 31);
    CHECK_EQ_INT(m.e[0].mask, NET_P_POS | NET_P_HITS);
    CHECK_EQ_INT(m.e[0].d[0], -128);
    CHECK_EQ_INT(m.e[0].d[1], 127);
    CHECK_EQ_INT(m.e[0].d[2], -5);
    CHECK_EQ_INT(m.e[0].hits, 66);
    big = pstep_frame(3, -129, 1, &m);
    CHECK_EQ_INT(big - small, 3);
    CHECK_EQ_INT(m.e[0].slot == 31 && m.e[0].d[1] == -129 && m.e[0].d[0] == 3, 1);
    CHECK_EQ_INT(pstep_frame(128, 0, 0, &m) == big && m.e[0].d[0] == 128, 1);
    /* The bit on a slot with no step, or gone: refused. */
    for (k = 0; k < 2; k++) {
        netw_init(&w, buf, sizeof buf);
        net_list_begin(&w, NET_S_PLAYERS, 3);
        netw_u8(&w, 4 | NET_P_STEP);
        netw_u8(&w, k ? NET_P_GONE : NET_P_HITS);
        netw_u8(&w, 1);
        net_list_end(&w, 0, 1);
        CHECK_EQ_INT(net_get_players(buf + 2, buf[0] | (buf[1] << 8), &m), 0);
    }
}

/* The offset where frames a and b (same length) first differ. */
static int differ(const uint8_t *a, const uint8_t *b, int n)
{
    int i;

    for (i = 0; i < n && a[i] == b[i]; i++)
        ;
    return i;
}

/* und-: S_DIM and C_DIM read back; a world past the one below (a byte
 * set to 2 in a good frame: the writers refuse it) is refused, in them
 * and in the welcome. */
static void test_dim(void)
{
    static uint8_t buf[2048], buf2[2048];
    static NetWelcome wm, back;
    NetDim d, e;
    NetW w, w2;
    int at;

    memset(&d, 0, sizeof d);
    d.dim = 1;
    d.pos.x = -5 * NET_POS_ONE;
    d.pos.y = 31 * NET_POS_ONE;
    netw_init(&w, buf, sizeof buf);
    CHECK_EQ_INT(net_put_dim(&w, NET_S_DIM, &d), 1);
    CHECK_EQ_INT(net_get_dim(buf + 2, w.n - 2, NET_S_DIM, &e), 1);
    CHECK_EQ_INT(e.dim == 1 && e.pos.x == d.pos.x && e.pos.y == d.pos.y, 1);
    CHECK_EQ_INT(net_get_dim(buf + 2, w.n - 2, NET_C_DIM, &e), 0); /* not the type asked for */
    buf[3] = DIM_COUNT; /* not a row */
    CHECK_EQ_INT(net_get_dim(buf + 2, w.n - 2, NET_S_DIM, &e), 0);
    d.dim = DIM_COUNT;
    CHECK_EQ_INT(net_put_dim(&w, NET_C_DIM, &d), 0);
    memset(&wm, 0, sizeof wm);
    wm.view = 4;
    netw_init(&w, buf, sizeof buf);
    net_put_welcome(&w, &wm);
    wm.dim = 1;
    netw_init(&w2, buf2, sizeof buf2);
    net_put_welcome(&w2, &wm);
    CHECK_EQ_INT(w.n == w2.n && w.n > 0, 1);
    CHECK_EQ_INT(net_get_welcome(buf2 + 2, w2.n - 2, &back) && back.dim == 1, 1);
    CHECK_EQ_INT(net_get_welcome(buf + 2, w.n - 2, &back) && back.dim == 0, 1);
    at = differ(buf, buf2, w.n);
    CHECK_EQ_INT(at < w.n, 1);
    buf2[at] = DIM_COUNT;
    CHECK_EQ_INT(net_get_welcome(buf2 + 2, w2.n - 2, &back), 0);
}

void test_net_dim(void)
{
    test_player_step();
    test_dim();
}
