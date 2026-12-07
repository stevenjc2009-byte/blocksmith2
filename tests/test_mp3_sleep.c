#include <math.h>
#include <stdio.h>
#include <string.h>

#include "bed.h"
#include "netsleep.h"
#include "srvbots.h"
#include "test.h"
#include "test_mp.h"

/* MP-3: on a server the night is the server's. L on a bed at night there
 * asks to sleep (the 3DS's own time stays), the player's moves say they
 * are in bed until they get up, die or the morning comes; the server tells
 * all who is in bed and, once server.cfg's "sleep" percent of the players
 * (alive, above, not crossing) are, makes it the next morning for all. The
 * time sent keeps the moon's day (it was cut to the time of day). */

enum { A, B, C };

static SrvConn *conn(const char *name)
{
    int i;

    for (i = 0; i < NET_SLOTS; i++)
        if (g_srv->player[i] && !strcmp(g_srv->player[i]->name, name))
            return g_srv->player[i];
    return NULL;
}

static int near(float a, float b)
{
    return fabsf(a - b) < 0.001f;
}

/* bed_use() on a server: the bed kept, the time not jumped, asked once. */
static void bed_online(void)
{
    Survival s;
    float t = 2.6f;

    memset(&s, 0, sizeof s);
    bed_shared(true);
    CHECK_EQ_INT(bed_sleep_asked(), 0);
    CHECK_EQ_INT(bed_use(&s, &t, 1, 2, 3), 0);
    CHECK_EQ_INT(near(t, 2.6f), 1);
    CHECK_EQ_INT(s.bed && s.bed_x == 1 && s.bed_y == 2 && s.bed_z == 3, 1);
    CHECK_EQ_INT(bed_sleep_asked(), 1);
    CHECK_EQ_INT(bed_sleep_asked(), 0); /* once */
    t = 2.3f; /* the day: only the bed */
    CHECK_EQ_INT(bed_use(&s, &t, 1, 2, 3), 0);
    CHECK_EQ_INT(bed_sleep_asked(), 0);
    CHECK_EQ_INT(bed_use_in(1, &s, &t, 1, 2, 3), 0); /* below: nothing */
    bed_shared(false); /* alone: the night jumps as ever */
    t = 2.6f;
    CHECK_EQ_INT(bed_use(&s, &t, 1, 2, 3), 1);
    CHECK_EQ_INT(near(t, 3.0f), 1);
    CHECK_EQ_INT(bed_sleep_asked(), 0);
}

static void client(void)
{
    NetSleep ns;

    CHECK_EQ_INT(near(netsleep_daytime(3u * 65536u + 32768u), 3.5f), 1); /* the day kept */
    CHECK_EQ_INT(near(netsleep_daytime(0x4000u), 0.25f), 1);
    CHECK_EQ_INT(near(netsleep_daytime(9u * 65536u), 1.0f), 1); /* past the moon's days: round */
    memset(&ns, 0, sizeof ns);
    CHECK_EQ_INT(netsleep_step(&ns, false, 0.0f, 0.0f, false, 0.6f), 0);
    CHECK_EQ_INT(netsleep_step(&ns, true, 0.0f, 0.0f, false, 0.6f), 1);
    CHECK_EQ_INT(netsleep_step(&ns, false, 0.5f, 0.3f, false, 0.62f), 1); /* shifting in bed */
    CHECK_EQ_INT(netsleep_step(&ns, false, 1.5f, 0.0f, false, 0.62f), 0); /* got up */
    CHECK_EQ_INT(netsleep_step(&ns, false, 0.0f, 0.0f, false, 0.62f), 0); /* stays up */
    CHECK_EQ_INT(netsleep_step(&ns, true, 0.0f, 0.0f, false, 0.6f), 1);
    CHECK_EQ_INT(netsleep_step(&ns, false, 0.0f, -1.5f, false, 0.6f), 0); /* up, the other way */
    CHECK_EQ_INT(netsleep_step(&ns, true, 0.0f, 0.0f, false, 0.6f), 1);
    CHECK_EQ_INT(netsleep_step(&ns, false, 0.0f, 0.0f, true, 0.6f), 0); /* died */
    CHECK_EQ_INT(netsleep_step(&ns, true, 0.0f, 0.0f, false, 4.9f), 1);
    CHECK_EQ_INT(netsleep_step(&ns, false, 0.0f, 0.0f, false, 5.01f), 0); /* morning */
    CHECK_EQ_INT(netsleep_step(&ns, true, 0.0f, 0.0f, false, 5.3f), 0); /* asked in the day */
}

static void config(void)
{
    SrvConfig cfg;

    srv_config_default(&cfg);
    CHECK_EQ_INT(cfg.sleep, 50);
    srv_config_more(&cfg, "sleep", "100");
    CHECK_EQ_INT(cfg.sleep, 100);
    srv_config_more(&cfg, "sleep", "250");
    CHECK_EQ_INT(cfg.sleep, 100);
    srv_config_more(&cfg, "sleep", "0");
    CHECK_EQ_INT(cfg.sleep, 1);
    srv_config_more(&cfg, "sleep", "30");
    CHECK_EQ_INT(cfg.sleep, 30);
}

static float px, py, pz;

static void lie(int b, uint8_t flags)
{
    bots_move_flags(b, px + (float)b, py, pz, flags);
}

static void clear_text(void)
{
    g_bot[A].last_text[0] = g_bot[B].last_text[0] = g_bot[C].last_text[0] = 0;
}

static void server(void)
{
    float t;

    CHECK_EQ_INT(bots_server(true), 1);
    CHECK_EQ_INT(g_srv->cfg.sleep, 50);
    CHECK_EQ_INT(bots_connect(A, 0x7F000071u, "ALICE", 71), 1);
    CHECK_EQ_INT(bots_connect(B, 0x7F000072u, "BOB", 72), 1);
    CHECK_EQ_INT(bots_connect(C, 0x7F000073u, "CAROL", 73), 1);
    px = net_unfix(g_bot[A].nc.welcome.pos.x);
    py = net_unfix(g_bot[A].nc.welcome.pos.y);
    pz = net_unfix(g_bot[A].nc.welcome.pos.z);
    lie(A, 0);
    lie(B, 0);
    lie(C, 0);
    bots_run(0.5);
    CHECK_EQ_INT(conn("ALICE") && conn("BOB") && conn("CAROL"), 1);
    if (!conn("ALICE") || !conn("BOB") || !conn("CAROL"))
        return;
    /* the day: in bed says nothing, the time goes on */
    g_srv->daytime = 4.3f;
    clear_text();
    lie(A, NET_F_SLEEP);
    lie(B, NET_F_SLEEP);
    bots_run(0.3);
    CHECK_EQ_INT(g_bot[C].last_text[0], 0);
    CHECK_EQ_INT(g_srv->daytime > 4.29f && g_srv->daytime < 4.4f, 1);
    lie(A, 0);
    lie(B, 0);
    bots_run(0.3);
    /* the night: one of three is not half */
    g_srv->daytime = 4.6f;
    clear_text();
    lie(A, NET_F_SLEEP);
    bots_run(0.3);
    CHECK_EQ_INT(strcmp(g_bot[C].last_text, "ALICE IS IN BED (1 OF 2)"), 0);
    CHECK_EQ_INT(strcmp(g_bot[A].last_text, "ALICE IS IN BED (1 OF 2)"), 0);
    CHECK_EQ_INT(bed_night(g_srv->daytime), 1);
    clear_text();
    bots_run(0.5); /* still in bed: told once */
    CHECK_EQ_INT(g_bot[C].last_text[0], 0);
    /* two of three: the next morning, for all */
    bots_clear(C);
    lie(B, NET_F_SLEEP);
    bots_run(0.3);
    t = g_srv->daytime;
    CHECK_EQ_INT((int)floorf(t), 5);
    CHECK_EQ_INT(t - floorf(t) < 0.02f, 1);
    CHECK_EQ_INT(strcmp(g_bot[C].last_text, "THE NIGHT WAS SLEPT AWAY"), 0);
    CHECK_EQ_INT(bots_events(C, NETC_EV_TIME) >= 1, 1);
    CHECK_EQ_INT((int)(g_bot[C].nc.daytime >> 16), 5); /* the moon's day goes with it */
    lie(A, 0);
    lie(B, 0);
    bots_run(0.3);
    /* the dead are not counted: one of two is half */
    g_srv->daytime = 5.7f;
    lie(C, NET_F_DEAD);
    bots_run(0.3);
    clear_text();
    lie(A, NET_F_SLEEP);
    bots_run(0.3);
    CHECK_EQ_INT((int)floorf(g_srv->daytime), 6);
    CHECK_EQ_INT(strcmp(g_bot[B].last_text, "THE NIGHT WAS SLEPT AWAY"), 0);
    lie(A, 0);
    lie(C, 0);
    bots_run(0.3);
    /* nor those in the other world */
    g_srv->daytime = 6.7f;
    conn("CAROL")->dim = 1;
    lie(A, NET_F_SLEEP);
    bots_run(0.3);
    CHECK_EQ_INT((int)floorf(g_srv->daytime), 7);
    conn("CAROL")->dim = 0;
    lie(A, 0);
    bots_run(0.3);
    /* nor those crossing between the worlds */
    g_srv->daytime = 6.7f;
    conn("CAROL")->crossing = true;
    lie(A, NET_F_SLEEP);
    bots_run(0.3);
    CHECK_EQ_INT((int)floorf(g_srv->daytime), 7);
    conn("CAROL")->crossing = false;
    lie(A, 0);
    bots_run(0.3);
    /* a dead one's flag is no sleep */
    g_srv->daytime = 7.7f;
    clear_text();
    lie(A, NET_F_SLEEP | NET_F_DEAD);
    lie(B, NET_F_SLEEP | NET_F_DEAD);
    bots_run(0.3);
    CHECK_EQ_INT((int)floorf(g_srv->daytime), 7);
    CHECK_EQ_INT(g_bot[C].last_text[0], 0);
    lie(A, 0);
    lie(B, 0);
    bots_run(0.3);
    /* sleep = 100: all three */
    g_srv->cfg.sleep = 100;
    g_srv->daytime = 7.7f;
    clear_text();
    lie(A, NET_F_SLEEP);
    lie(B, NET_F_SLEEP);
    bots_run(0.3);
    CHECK_EQ_INT(strcmp(g_bot[C].last_text, "BOB IS IN BED (2 OF 3)"), 0);
    CHECK_EQ_INT((int)floorf(g_srv->daytime), 7);
    lie(C, NET_F_SLEEP);
    bots_run(0.3);
    CHECK_EQ_INT((int)floorf(g_srv->daytime), 0); /* past the moon's 8 days: round */
    CHECK_EQ_INT(g_srv->daytime < 0.02f, 1);
    CHECK_EQ_INT((int)(g_bot[C].nc.daytime >> 16), 0); /* as sent */
    bots_server_stop();
}

void test_mp3_sleep(void)
{
    bed_online();
    client();
    config();
    server();
}
