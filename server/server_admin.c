#define _POSIX_C_SOURCE 200809L

#include "server_net.h"

#include <stdio.h>
#include <string.h>

#ifndef _WIN32
#include <sys/select.h>
#include <unistd.h>
#endif

/* mp-: bs2server's admin lines and its console (server_net.h). */

#define LOCALHOST 0x7F000001u
#define END "\n.\n"

bool srv_admin_open(SrvAdmin *ad, int port)
{
    int i;

    memset(ad, 0, sizeof *ad);
    for (i = 0; i < SRV_ADMINS; i++)
        ad->a[i].s = SOCK_NONE;
    ad->listen = sock_listen(LOCALHOST, port);
    return ad->listen != SOCK_NONE;
}

void srv_admin_close(SrvAdmin *ad)
{
    int i;

    for (i = 0; i < SRV_ADMINS; i++)
        sock_close(ad->a[i].s);
    sock_close(ad->listen);
}

int srv_admin_socks(const SrvAdmin *ad, Sock *wait, bool *want)
{
    int i, n = 0;

    wait[n] = ad->listen;
    want[n++] = false;
    for (i = 0; i < SRV_ADMINS; i++)
        if (ad->a[i].s != SOCK_NONE) {
            wait[n] = ad->a[i].s;
            want[n++] = ad->a[i].out_n > 0;
        }
    return n;
}

static void drop(SrvAdminConn *a)
{
    sock_close(a->s);
    a->s = SOCK_NONE;
}

static void answer(SrvAdminConn *a, Server *s, const char *line)
{
    static char reply[SRV_ADMIN_OUT];
    int room = SRV_ADMIN_OUT - a->out_n - (int)sizeof END, n;

    if ((line[0] | 32) == 'd' && (line[1] == 0 || line[1] == ' '))
        n = srv_dash_text(s, reply, sizeof reply);
    else {
        srv_admin(s, line, reply, sizeof reply);
        n = (int)strlen(reply);
    }
    if (n > room)
        n = room < 0 ? 0 : room;
    memcpy(a->out + a->out_n, reply, (size_t)n);
    a->out_n += n;
    memcpy(a->out + a->out_n, END, sizeof END - 1);
    a->out_n += (int)sizeof END - 1;
}

void srv_admin_poll(SrvAdmin *ad, Server *s)
{
    uint32_t ip;
    Sock k;
    int i;

    while ((k = sock_accept(ad->listen, &ip)) != SOCK_NONE) {
        for (i = 0; i < SRV_ADMINS && ad->a[i].s != SOCK_NONE; i++)
            ;
        if (i == SRV_ADMINS || ip != LOCALHOST) {
            sock_close(k);
            continue;
        }
        memset(&ad->a[i], 0, sizeof ad->a[i]);
        ad->a[i].s = k;
    }
    for (i = 0; i < SRV_ADMINS; i++) {
        SrvAdminConn *a = &ad->a[i];
        int n;
        char *nl;

        if (a->s == SOCK_NONE)
            continue;
        n = sock_read(a->s, a->in + a->in_n, SRV_ADMIN_IN - 1 - a->in_n);
        if (n < 0) {
            drop(a);
            continue;
        }
        a->in_n += n;
        a->in[a->in_n] = 0;
        while ((nl = strchr(a->in, '\n')) != NULL) {
            *nl = 0;
            if (nl > a->in && nl[-1] == '\r')
                nl[-1] = 0;
            answer(a, s, a->in);
            a->in_n -= (int)(nl + 1 - a->in);
            memmove(a->in, nl + 1, (size_t)a->in_n + 1);
        }
        if (a->in_n >= SRV_ADMIN_IN - 1) { /* a line too long */
            drop(a);
            continue;
        }
        if (a->out_n > 0) {
            n = sock_write(a->s, a->out, a->out_n);
            if (n < 0) {
                drop(a);
                continue;
            }
            memmove(a->out, a->out + n, (size_t)(a->out_n - n));
            a->out_n -= n;
        }
    }
}

/* Send line and gather the answer (up to the "." line) into out. */
static bool ask(Sock k, const char *line, char *out, int cap)
{
    char msg[SRV_ADMIN_IN];
    int n = snprintf(msg, sizeof msg, "%s\n", line), got = 0, sent = 0;
    double until = sock_now() + 3.0;

    out[0] = 0;
    while (sent < n && sock_now() < until) {
        int k2 = sock_write(k, msg + sent, n - sent);

        if (k2 < 0)
            return false;
        sent += k2;
    }
    while (sock_now() < until) {
        int r;
        char *end;

        sock_wait(&k, NULL, 1, 50);
        r = sock_read(k, out + got, cap - 1 - got);
        if (r < 0)
            return false;
        got += r;
        out[got] = 0;
        if ((end = strstr(out, END)) != NULL || (got >= 2 && !strncmp(out, "." "\n", 2))) {
            if (end)
                end[1] = 0;
            else
                out[0] = 0;
            return true;
        }
        if (got >= cap - 1)
            return true;
    }
    return false;
}

int srv_admin_send(int port, const char *line)
{
    static char reply[SRV_ADMIN_OUT];
    Sock k = sock_connect(LOCALHOST, port + 1);
    bool ok;

    if (k == SOCK_NONE) {
        fprintf(stderr, "bs2server: no server on port %d\n", port);
        return 1;
    }
    ok = ask(k, line, reply, sizeof reply);
    fputs(reply, stdout);
    sock_close(k);
    return ok ? 0 : 1;
}

/* A line typed at the console, if one is waiting (not on Windows). */
static bool typed(char *line, int cap)
{
#ifdef _WIN32
    (void)line;
    (void)cap;
    return false;
#else
    fd_set r;
    struct timeval tv = {0, 0};

    FD_ZERO(&r);
    FD_SET(0, &r);
    if (select(1, &r, NULL, NULL, &tv) <= 0 || !fgets(line, cap, stdin))
        return false;
    line[strcspn(line, "\r\n")] = 0;
    return true;
#endif
}

int srv_dash_run(int port, volatile sig_atomic_t *stop)
{
    static char screen[SRV_ADMIN_OUT], said[SRV_ADMIN_OUT];
    Sock k = SOCK_NONE;
    double next = 0.0;
    char line[SRV_ADMIN_IN];

    said[0] = 0;
    while (!*stop) {
        if (k == SOCK_NONE && (k = sock_connect(LOCALHOST, port + 1)) == SOCK_NONE) {
            printf("\033[H\033[2Jwaiting for the server on port %d ...\n", port);
            fflush(stdout);
            sock_sleep_ms(2000);
            continue;
        }
        if (typed(line, sizeof line) && line[0]) {
            if (!ask(k, line, said, sizeof said)) {
                sock_close(k);
                k = SOCK_NONE;
                continue;
            }
            next = 0.0; /* show it now */
        }
        if (sock_now() >= next) {
            if (!ask(k, "D", screen, sizeof screen)) {
                sock_close(k);
                k = SOCK_NONE;
                continue;
            }
            printf("\033[H\033[2J%s\n%s> ", screen, said);
            fflush(stdout);
            next = sock_now() + 2.0;
        }
        sock_sleep_ms(100);
    }
    sock_close(k);
    return 0;
}
