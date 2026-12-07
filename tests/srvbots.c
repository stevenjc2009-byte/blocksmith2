#include "srvbots.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test.h"

/* mp-: the server-and-bots rig the server tests share (srvbots.h). */

Server *g_srv;
Bot g_bot[BOTS];
double g_now;

void bots_wipe(void)
{
    const char *files[] = {"world.dat", "world.dat.tmp", "bans.txt", "bans.txt.tmp", "under/world.dat",
                           "under/world.dat.tmp", "ops.txt", "ops.txt.tmp", "homes.txt", "homes.txt.tmp", /* MP-2 */
                           "claims.txt", "claims.txt.tmp", /* MP-5 */
                           "marks.txt", "marks.txt.tmp"}; /* UI-1 */
    const char *dirs[] = {"regions", "under/regions"}; /* und-: the world below's too */
    char path[300];
    DIR *d;
    struct dirent *e;
    unsigned i;

    for (i = 0; i < sizeof files / sizeof files[0]; i++) {
        snprintf(path, sizeof path, "%s/%s", BOTS_ROOT, files[i]);
        remove(path);
    }
    for (i = 0; i < sizeof dirs / sizeof dirs[0]; i++) {
        snprintf(path, sizeof path, "%s/%s", BOTS_ROOT, dirs[i]);
        if ((d = opendir(path)) == NULL)
            continue;
        while ((e = readdir(d)) != NULL)
            if (e->d_name[0] == 'r') {
                snprintf(path, sizeof path, "%s/%s/%s", BOTS_ROOT, dirs[i], e->d_name);
                remove(path);
            }
        closedir(d);
    }
}

bool bots_server(bool wipe)
{
    SrvConfig cfg;
    int b;

    if (wipe)
        bots_wipe();
    srv_config_default(&cfg);
    cfg.seed = 2026, cfg.seed_set = true; /* no server.cfg written here */
    cfg.view = 3;
    snprintf(cfg.dir, sizeof cfg.dir, "%s", BOTS_ROOT);
    if (!g_srv)
        g_srv = malloc(sizeof *g_srv);
    for (b = 0; b < BOTS; b++)
        g_bot[b].open = false;
    g_now = 1000.0;
    if (!g_srv || !srv_init(g_srv, &cfg))
        return false;
    g_srv->echo = getenv("MP_ECHO") != NULL; /* MP_ECHO=1: its log on stdout */
    return true;
}

void bots_server_stop(void)
{
    int b;

    srv_save(g_srv);
    srv_free(g_srv);
    for (b = 0; b < BOTS; b++) {
        if (g_bot[b].open)
            netclient_free(&g_bot[b].nc);
        g_bot[b].open = false;
    }
}

bool bots_connect(int b, uint32_t ip, const char *name, uint8_t id0)
{
    return bots_connect_pre(b, ip, NULL, 0, false, name, id0);
}

bool bots_connect_pre(int b, uint32_t ip, const uint8_t *pre, int n, bool split, const char *name, uint8_t id0)
{
    Bot *bot = &g_bot[b];
    uint8_t id[NET_ID_BYTES] = {id0, 0x5A, 1, 2, 3, 4, 5, 6}, outfit[NET_OUTFIT] = {0};

    memset(bot->count, 0, sizeof bot->count);
    bot->edit_n = 0;
    bot->closed_by_server = false;
    bot->ip = ip;
    bot->pre_n = 0;
    bot->id = srv_accept(g_srv, ip, g_now);
    if (bot->id < 0)
        return false;
    if (n > 0 && split) {
        int i;

        for (i = 0; i < n; i++)
            srv_input(g_srv, bot->id, pre + i, 1);
    } else if (n > 0) {
        memcpy(bot->pre, pre, (size_t)n);
        bot->pre_n = n;
    }
    netclient_init(&bot->nc, id, name, outfit);
    netclient_start(&bot->nc);
    bot->open = true;
    bots_pump();
    return true;
}

void (*g_bots_event)(int b, const NetEvent *ev);

static void record(Bot *bot)
{
    NetEvent ev;

    while (netclient_event(&bot->nc, &ev)) {
        if (g_bots_event)
            g_bots_event((int)(bot - g_bot), &ev);
        if (ev.type >= 0 && ev.type < 32)
            bot->count[ev.type]++;
        if (ev.type == NETC_EV_EDIT && bot->edit_n < 256) {
            int *e = bot->edit[bot->edit_n++];

            e[0] = ev.x;
            e[1] = ev.y;
            e[2] = ev.z;
            e[3] = ev.block;
        }
        if (ev.type == NETC_EV_CHAT || ev.type == NETC_EV_KICKED || ev.type == NETC_EV_REJECTED)
            snprintf(bot->last_text, sizeof bot->last_text, "%s", ev.text);
    }
}

void bots_pump(void)
{
    int round, b;

    for (round = 0; round < 50; round++) {
        bool moved = false;

        for (b = 0; b < BOTS; b++) {
            Bot *bot = &g_bot[b];
            const uint8_t *p;
            int n;

            if (!bot->open)
                continue;
            if ((n = netclient_out(&bot->nc, &p)) > 0) {
                if (bot->pre_n > 0 && n <= 400) { /* one piece: the header, then the hello */
                    static uint8_t joined[512];

                    memcpy(joined, bot->pre, (size_t)bot->pre_n);
                    memcpy(joined + bot->pre_n, p, (size_t)n);
                    srv_input(g_srv, bot->id, joined, bot->pre_n + n);
                } else {
                    srv_input(g_srv, bot->id, p, n);
                }
                bot->pre_n = 0;
                netclient_sent(&bot->nc, n);
                moved = true;
            }
            if ((n = srv_output(g_srv, bot->id, &p)) > 0) {
                CHECK_EQ_INT(netclient_feed(&bot->nc, p, n), 1); /* nothing broken comes */
                srv_sent(g_srv, bot->id, n);
                moved = true;
            }
            record(bot);
            if (srv_closing(g_srv, bot->id) && srv_output(g_srv, bot->id, &p) == 0) {
                srv_closed(g_srv, bot->id); /* the socket closes */
                bot->open = false;
                bot->closed_by_server = true;
                netclient_free(&bot->nc);
                moved = true;
            }
        }
        if (!moved)
            return;
    }
}

void bots_run(double secs)
{
    int b;

    for (; secs > 0.0; secs -= SRV_TICK) {
        g_now += SRV_TICK;
        srv_tick(g_srv, g_now);
        for (b = 0; b < BOTS; b++)
            if (g_bot[b].open)
                netclient_tick(&g_bot[b].nc, (float)SRV_TICK);
        bots_pump();
    }
}

void bots_move(int b, float x, float y, float z)
{
    bots_move_flags(b, x, y, z, 0);
}

void bots_move_flags(int b, float x, float y, float z, uint8_t flags)
{
    NetState st;

    memset(&st, 0, sizeof st);
    st.flags = flags;
    st.pos.x = net_fix(x);
    st.pos.y = net_fix(y);
    st.pos.z = net_fix(z);
    st.health = 20;
    netclient_set_state(&g_bot[b].nc, &st);
}

void bots_clear(int b)
{
    memset(g_bot[b].count, 0, sizeof g_bot[b].count);
    g_bot[b].edit_n = 0;
    g_bot[b].last_text[0] = 0;
}

int bots_events(int b, int type)
{
    return type >= 0 && type < 32 ? g_bot[b].count[type] : 0;
}

int bots_edit_at(int b, int x, int y, int z)
{
    int i, block = -1;

    for (i = 0; i < g_bot[b].edit_n; i++)
        if (g_bot[b].edit[i][0] == x && g_bot[b].edit[i][1] == y && g_bot[b].edit[i][2] == z)
            block = g_bot[b].edit[i][3];
    return block;
}
