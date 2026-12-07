#include <stdio.h>
#include <string.h>

#include "srvbots.h"
#include "test.h"
#include "test_mp.h"

/* UI-1 on a server: a player's waypoints (NET_C_MARK) kept by its 3DS's id
 * in marks.txt; the shared ones told to the others (NET_S_MARK), a private
 * one never; un-shared or removed: flags 0 to the others; told back on
 * joining (ours with no owner, others' shared with theirs), SRV_MARKS_JOIN
 * of others' at most; names cleaned; each costs an edit token. */

enum { A, B, C, D };

#define SH (NET_MARK_LIVE | NET_MARK_SHARED)

static NetMark s_last[BOTS]; /* the last NET_S_MARK each bot was told */
static int s_own[BOTS];       /* and how many of them were its own (owner "") */

static void on_event(int b, const NetEvent *ev)
{
    if (ev->type == NETC_EV_MARK) {
        s_last[b] = g_bot[b].nc.mark_ring[ev->slot % NETC_MARK_RING];
        s_own[b] += s_last[b].owner[0] == 0;
    }
}

static SrvConn *conn(const char *name)
{
    int i;

    for (i = 0; i < NET_SLOTS; i++)
        if (g_srv->player[i] && !strcmp(g_srv->player[i]->name, name))
            return g_srv->player[i];
    return NULL;
}

static void clear_all(void)
{
    int b;

    for (b = 0; b < BOTS; b++) {
        bots_clear(b);
        memset(&s_last[b], 0xEE, sizeof s_last[b]);
        s_own[b] = 0;
    }
}

/* Bot b sets its waypoint index (flags 0: gone); the others' news. */
static void send(int b, int index, int flags, const char *name, int x, int z)
{
    NetMark m;

    memset(&m, 0, sizeof m);
    m.index = (uint8_t)index;
    m.flags = (uint8_t)flags;
    m.color = (uint8_t)index;
    m.x = x;
    m.z = z;
    snprintf(m.name, sizeof m.name, "%s", name);
    clear_all();
    netclient_mark(&g_bot[b].nc, &m);
    bots_run(0.3);
}

static int told(int b)
{
    return bots_events(b, NETC_EV_MARK);
}

static void join2(void)
{
    CHECK_EQ_INT(bots_connect(A, 0x7F000091u, "ALICE", 91), 1);
    CHECK_EQ_INT(bots_connect(B, 0x7F000092u, "BOB", 92), 1);
    bots_run(0.5);
}

static void live(void)
{
    SrvConn *ca;
    int i;

    CHECK_EQ_INT(bots_server(true), 1);
    CHECK_EQ_INT(g_srv->ex.marks_n, 0); /* a world from before UI-1: none */
    join2();
    send(A, 0, SH, "home", 100, -50);
    CHECK_EQ_INT(told(B), 1);
    CHECK_EQ_INT(strcmp(s_last[B].owner, "ALICE"), 0);
    CHECK_EQ_INT(strcmp(s_last[B].name, "HOME"), 0); /* cleaned: capitals */
    CHECK_EQ_INT(s_last[B].index == 0 && s_last[B].flags == SH && s_last[B].x == 100 && s_last[B].z == -50, 1);
    CHECK_EQ_INT(told(A), 0); /* not back to its owner */
    CHECK_EQ_INT(g_srv->ex.marks_n, 1);
    CHECK_EQ_INT(g_srv->ex.marks_dirty, 1);
    send(A, 1, NET_MARK_LIVE, "secret", 7, 7);
    CHECK_EQ_INT(told(B), 0); /* private: never told */
    CHECK_EQ_INT(g_srv->ex.marks_n, 2);
    send(A, 0, NET_MARK_LIVE, "home", 100, -50); /* un-shared: gone for the others */
    CHECK_EQ_INT(told(B), 1);
    CHECK_EQ_INT(s_last[B].index == 0 && s_last[B].flags == 0 && !strcmp(s_last[B].owner, "ALICE"), 1);
    send(A, 0, NET_MARK_LIVE, "home2", 100, -50); /* private, changed: still nothing */
    CHECK_EQ_INT(told(B), 0);
    send(A, 1, SH, "secret", 7, 7);
    CHECK_EQ_INT(told(B) == 1 && s_last[B].flags == SH && s_last[B].index == 1, 1);
    send(A, 1, 0, "", 0, 0); /* removed while shared */
    CHECK_EQ_INT(told(B) == 1 && s_last[B].flags == 0 && s_last[B].index == 1, 1);
    CHECK_EQ_INT(g_srv->ex.marks_n, 1);
    send(A, 5, 0, "", 0, 0); /* removing none: nothing */
    CHECK_EQ_INT(told(B), 0);
    CHECK_EQ_INT(g_srv->ex.marks_n, 1);
    /* Blank: "MARK n". B's 0 is not A's 0 (by id). */
    send(B, 0, SH, "   ", 1, 2);
    CHECK_EQ_INT(told(A) == 1 && !strcmp(s_last[A].name, "MARK 1") && !strcmp(s_last[A].owner, "BOB"), 1);
    CHECK_EQ_INT(g_srv->ex.marks_n, 2);
    /* No token: not taken. */
    ca = conn("ALICE");
    if (ca)
        ca->tokens = -10.0f; /* a tick gives back 2: still none when it comes */
    send(A, 2, SH, "broke", 3, 3);
    CHECK_EQ_INT(told(B), 0);
    CHECK_EQ_INT(g_srv->ex.marks_n, 2);
    bots_run(1.0); /* tokens back */
    /* Room for one: taken; then full: no more. */
    for (i = g_srv->ex.marks_n; i < SRV_MARKS_MAX - 1; i++) {
        SrvMark *k = &g_srv->ex.marks[i];

        memset(k, 0, sizeof *k);
        k->owner[0] = (uint8_t)(i & 255);
        k->owner[1] = 0xEE;
        k->owner[2] = (uint8_t)(i >> 8);
        snprintf(k->who, sizeof k->who, "Q%d", i);
        k->m.index = (uint8_t)(i % NET_MARK_MAX);
        k->m.flags = SH;
        snprintf(k->m.name, sizeof k->m.name, "Q");
    }
    g_srv->ex.marks_n = SRV_MARKS_MAX - 1;
    send(A, 3, SH, "last", 3, 3);
    CHECK_EQ_INT(told(B), 1);
    CHECK_EQ_INT(g_srv->ex.marks_n, SRV_MARKS_MAX);
    send(A, 4, SH, "late", 3, 3);
    CHECK_EQ_INT(told(B), 0);
    CHECK_EQ_INT(g_srv->ex.marks_n, SRV_MARKS_MAX);
    /* A late joiner: others' shared ones, SRV_MARKS_JOIN at most. */
    clear_all();
    CHECK_EQ_INT(bots_connect(C, 0x7F000093u, "CAROL", 93), 1);
    bots_run(0.5);
    CHECK_EQ_INT(told(C), SRV_MARKS_JOIN);
    g_srv->ex.marks_n = 2;
    clear_all();
    CHECK_EQ_INT(bots_connect(D, 0x7F000094u, "DAN", 94), 1);
    bots_run(0.5);
    CHECK_EQ_INT(told(D), 1); /* BOB's shared one; ALICE's is private */
    CHECK_EQ_INT(strcmp(s_last[D].owner, "BOB"), 0);
    bots_server_stop();
}

/* Through a restart: ours told back with no owner; junk lines passed over;
 * wiped: none. */
static void kept(void)
{
    char path[300];
    FILE *f;

    CHECK_EQ_INT(bots_server(false), 1);
    CHECK_EQ_INT(g_srv->ex.marks_n, 2);
    CHECK_EQ_INT(g_srv->ex.marks_dirty, 0);
    clear_all();
    CHECK_EQ_INT(bots_connect(A, 0x7F000091u, "ALICE", 91), 1);
    bots_run(0.5);
    CHECK_EQ_INT(told(A), 2); /* its private one, BOB's shared one */
    CHECK_EQ_INT(g_srv->ex.marks[0].who[0] != 0, 1);
    CHECK_EQ_INT(s_own[A], 1); /* ours: no owner */
    CHECK_EQ_INT(strcmp(s_last[A].owner, "BOB"), 0);
    bots_server_stop();
    snprintf(path, sizeof path, "%s/marks.txt", BOTS_ROOT);
    f = fopen(path, "w");
    CHECK_EQ_INT(f != NULL, 1);
    if (f) {
        fputs("M 5b5a010203040506 0 3 0 0 10 20 HOME\tALICE\n"     /* good */
              "M 5b5a010203040506 0 3 0 0 10 20 TWICE\tALICE\n"    /* again: passed over */
              "M zz5a010203040506 1 3 0 0 10 20 X\tALICE\n"        /* bad id */
              "M 5b5a010203040506 8 3 0 0 10 20 X\tALICE\n"        /* no such index */
              "M 5b5a010203040506 2 9 0 0 10 20 X\tALICE\n"        /* bad flags */
              "M 5b5a010203040506 3 3 0 5 10 20 X\tALICE\n"        /* no such world */
              "M 5b5a010203040506 4 3 0 0 99999999999 20 X\tALICE\n" /* far */
              "M 5b5a010203040506 5 3 0 0 10\n"                     /* short */
              "M 5c5a010203040506 6 1 2 1 -5 -6 MY PLACE\tMR B\n"  /* spaces kept */
              "X\n\n",
              f);
        fclose(f);
    }
    CHECK_EQ_INT(bots_server(false), 1);
    CHECK_EQ_INT(g_srv->ex.marks_n, 2);
    CHECK_EQ_INT(g_srv->ex.marks_n == 2 && !strcmp(g_srv->ex.marks[0].m.name, "HOME"), 1);
    CHECK_EQ_INT(g_srv->ex.marks_n == 2 && !strcmp(g_srv->ex.marks[1].m.name, "MY PLACE") &&
                     !strcmp(g_srv->ex.marks[1].who, "MR B") && g_srv->ex.marks[1].m.dim == 1 &&
                     g_srv->ex.marks[1].m.x == -5 && g_srv->ex.marks[1].m.color == 2,
                 1);
    bots_server_stop();
    CHECK_EQ_INT(bots_server(true), 1);
    CHECK_EQ_INT(g_srv->ex.marks_n, 0);
    bots_server_stop();
}

void test_ui1_mark(void)
{
    g_bots_event = on_event;
    live();
    kept();
    g_bots_event = NULL;
}
