#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "invite.h"
#include "server_net.h"
#include "sock.h"
#include "srv.h"

/* mp-: bs2server, the Blocksmith 2 dedicated server (docs/multiplayer.md).
 *
 *   bs2server [--dir world] [--port N] [--for SECONDS]   run the server
 *   bs2server --dash [--port N]       the console screen (keys K B U I S Q)
 *   bs2server --admin "k 2" [--port N]   one admin line, its answer printed
 *   bs2server --invite 203.0.113.5[:port]   the invite code for an address
 *
 * One thread, one select() loop: player sockets on the port, admin lines
 * on 127.0.0.1 at port + 1 (only this machine). */

static volatile sig_atomic_t g_stop;

static void on_signal(int sig)
{
    (void)sig;
    g_stop = 1;
}

static int usage(void)
{
    fprintf(stderr, "usage: bs2server [--dir D] [--port N] [--for S] | --dash | --admin LINE | --invite IP[:PORT]\n");
    return 2;
}

/* Bytes in from player id; false once its socket is gone. */
static bool read_conn(Server *s, Sock k, int id)
{
    static uint8_t buf[16384];
    int n, rounds;

    for (rounds = 0; rounds < 8; rounds++) {
        n = sock_read(k, buf, sizeof buf);
        if (n < 0)
            return false;
        if (n == 0)
            return true;
        srv_input(s, id, buf, n);
    }
    return true;
}

/* Bytes out to player id; false once its socket is to close. */
static bool write_conn(Server *s, Sock k, int id)
{
    const uint8_t *p;
    int n = srv_output(s, id, &p), sent;

    if (n > 0) {
        sent = sock_write(k, p, n);
        if (sent < 0)
            return false;
        srv_sent(s, id, sent);
    }
    return !(srv_closing(s, id) && srv_output(s, id, &p) == 0);
}

/* A new world's seed when server.cfg names none: the time, the clock's
 * fraction and where the stack is, mixed. */
static uint32_t fresh_seed(void)
{
    uint32_t h = (uint32_t)time(NULL) * 2654435761u;
    int here;

    h ^= (uint32_t)(sock_now() * 1000000.0);
    h ^= (uint32_t)(uintptr_t)&here;
    h ^= h >> 15;
    h *= 2246822519u;
    return h ^ (h >> 13);
}

static int run(const char *dir, int port, double for_secs)
{
    static Sock socks[SRV_CONNS];
    SrvConfig cfg;
    Server *s = malloc(sizeof *s);
    SrvAdmin admin;
    Sock l;
    double now, next_tick, stop_at;
    int i;

    if (!s)
        return 1;
    srv_config_load(&cfg, dir, fresh_seed());
    if (port > 0)
        cfg.port = port;
    if (!srv_init(s, &cfg)) {
        fprintf(stderr, "bs2server: cannot open the world in %s\n", dir);
        return 1;
    }
    s->echo = true;
    s->addrs_n = sock_local_addrs(s->addrs, 4);
    l = sock_listen(0, s->cfg.port);
    if (l == SOCK_NONE || !srv_admin_open(&admin, s->cfg.port + 1)) {
        fprintf(stderr, "bs2server: port %d or %d is in use\n", s->cfg.port, s->cfg.port + 1);
        srv_free(s);
        return 1;
    }
    for (i = 0; i < SRV_CONNS; i++)
        socks[i] = SOCK_NONE;
    srv_log(s, "listening on port %d (admin on 127.0.0.1:%d)", s->cfg.port, s->cfg.port + 1);
    now = sock_now();
    next_tick = now;
    stop_at = for_secs > 0.0 ? now + for_secs : 0.0;
    while (!g_stop && !s->quit && (stop_at == 0.0 || now < stop_at)) {
        Sock wait[1 + SRV_CONNS + SRV_ADMINS + 1];
        bool want[1 + SRV_CONNS + SRV_ADMINS + 1];
        const uint8_t *p;
        uint32_t ip;
        Sock k;
        int n = 0, ms;

        wait[n] = l;
        want[n++] = false;
        for (i = 0; i < SRV_CONNS; i++)
            if (socks[i] != SOCK_NONE) {
                wait[n] = socks[i];
                want[n++] = srv_output(s, i, &p) > 0;
            }
        n += srv_admin_socks(&admin, wait + n, want + n);
        ms = (int)((next_tick - sock_now()) * 1000.0);
        sock_wait(wait, want, n, ms < 0 ? 0 : ms > 50 ? 50 : ms);

        while ((k = sock_accept(l, &ip)) != SOCK_NONE) {
            int id = srv_accept(s, ip, sock_now());

            if (id < 0) {
                sock_close(k);
                continue;
            }
            socks[id] = k;
        }
        for (i = 0; i < SRV_CONNS; i++)
            if (socks[i] != SOCK_NONE && !read_conn(s, socks[i], i)) {
                sock_close(socks[i]);
                socks[i] = SOCK_NONE;
                srv_closed(s, i);
            }
        srv_admin_poll(&admin, s);
        now = sock_now();
        if (now >= next_tick) {
            double t0 = sock_now();

            double ms;

            srv_tick(s, now);
            ms = (sock_now() - t0) * 1000.0;
            s->tick_ms = s->tick_ms * 0.9f + (float)ms * 0.1f;
            s->tick_sum += ms; /* mp-: for the T command */
            s->tick_max = ms > s->tick_max ? ms : s->tick_max;
            s->tick_n++;
            next_tick += SRV_TICK;
            if (next_tick < now)
                next_tick = now + SRV_TICK;
        }
        for (i = 0; i < SRV_CONNS; i++)
            if (socks[i] != SOCK_NONE && !write_conn(s, socks[i], i)) {
                sock_close(socks[i]);
                socks[i] = SOCK_NONE;
                srv_closed(s, i);
            }
    }
    srv_log(s, "stopping");
    for (i = 0; i < NET_SLOTS; i++)
        if (s->player[i])
            srv_kick(s, i, "SERVER STOPPED");
    srv_save(s);
    for (i = 0; i < SRV_CONNS; i++)
        if (socks[i] != SOCK_NONE) {
            write_conn(s, socks[i], i); /* the kick, if it goes */
            sock_close(socks[i]);
        }
    srv_admin_close(&admin);
    sock_close(l);
    srv_free(s);
    free(s);
    return 0;
}

int main(int argc, char **argv)
{
    const char *dir = "world", *admin_line = NULL, *invite = NULL;
    double for_secs = 0.0;
    bool dash = false;
    int port = 0, i, rc;

    for (i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--dir") && i + 1 < argc)
            dir = argv[++i];
        else if (!strcmp(argv[i], "--port") && i + 1 < argc)
            port = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--for") && i + 1 < argc)
            for_secs = atof(argv[++i]);
        else if (!strcmp(argv[i], "--dash"))
            dash = true;
        else if (!strcmp(argv[i], "--admin") && i + 1 < argc)
            admin_line = argv[++i];
        else if (!strcmp(argv[i], "--invite") && i + 1 < argc)
            invite = argv[++i];
        else
            return usage();
    }
    if (invite) {
        uint32_t ip;
        int p;
        char code[INVITE_TEXT];

        if (!invite_parse(invite, &ip, &p))
            return usage();
        invite_make(ip, p, code);
        printf("%s\n", code);
        return 0;
    }
    if (!sock_start())
        return 1;
    signal(SIGINT, on_signal);
    signal(SIGTERM, on_signal);
    if (port <= 0) {
        SrvConfig cfg;
        char path[260];

        srv_config_default(&cfg);
        snprintf(path, sizeof path, "%s/server.cfg", dir);
        srv_config_read(&cfg, path);
        port = dash || admin_line ? cfg.port : 0;
    }
    if (admin_line)
        rc = srv_admin_send(port, admin_line);
    else if (dash)
        rc = srv_dash_run(port, &g_stop);
    else
        rc = run(dir, port, for_secs);
    sock_stop();
    return rc;
}
