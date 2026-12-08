#include "srv.h"

#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hostaddr.h"
#include "invite.h"

/* mp-: the server's console (srv.h): the screen the dashboard shows (on
 * the container's first terminal, docs/multiplayer.md) and the lines an
 * admin types there: K kick, B ban, U bans, I invite, S save, Q quit. */

typedef struct {
    char *p;
    int cap, n;
} Out;

static void put(Out *o, const char *fmt, ...)
{
    va_list ap;
    int k;

    if (o->n >= o->cap - 1)
        return;
    va_start(ap, fmt);
    k = vsnprintf(o->p + o->n, (size_t)(o->cap - o->n), fmt, ap);
    va_end(ap);
    if (k > 0)
        o->n = o->n + k < o->cap - 1 ? o->n + k : o->cap - 1;
}

static void clock_text(double seconds, char out[16])
{
    long t = seconds > 0.0 ? (long)seconds : 0;

    snprintf(out, 16, "%02ld:%02ld:%02ld", t / 3600 % 100, t / 60 % 60, t % 60);
}

static void invites(const Server *s, Out *o)
{
    int i;

    for (i = 0; i < s->addrs_n; i++) {
        char code[INVITE_TEXT], addr[INVITE_ADDR_TEXT];

        invite_make(s->addrs[i], s->cfg.port, code);
        invite_addr_text(s->addrs[i], s->cfg.port, addr);
        put(o, "  %-21s invite code %s\n", addr, code);
    }
    if (s->addrs_n == 0)
        put(o, "  (no address found: friends can type this machine's IP)\n");
    put(o, "  Over the internet: forward TCP port %d on the router to this machine,\n", s->cfg.port);
    put(o, "  then type I, a space and the router's public address for that code;\n");
    put(o, "  or, with a playit.gg tunnel, I, a space and its name:port to share.\n");
}

/* The code for an address typed after I (the router's public one). */
static bool invite_for(const Server *s, const char *arg, Out *o)
{
    char code[INVITE_TEXT], shown[HOSTADDR_TEXT];
    uint32_t ip;
    int port = s->cfg.port;
    HostAddr a;

    if (hostaddr_parse_name(arg, a.host, &a.port)) { /* a tunnel's name: no code can hold it */
        a.named = true;
        hostaddr_text(&a, shown);
        put(o, "  share this address: %s\n", shown);
        put(o, "  (an invite code holds only an IPv4 address: friends type %s on the join screen)\n", shown);
        return true;
    }
    if (!invite_parse(arg, &ip, &port)) {
        put(o, "not an address: %s\n", arg);
        return false;
    }
    if (!strchr(arg, ':'))
        port = s->cfg.port;
    invite_make(ip, port, code);
    put(o, "  invite code %s\n", code);
    return true;
}

int srv_dash_text(const Server *s, char *buf, int cap)
{
    Out o = {buf, cap, 0};
    char t[16];
    int i, l;
    unsigned long cells = 0;
    bool failed = false;

    buf[0] = 0;
    for (i = 0; i < DIM_COUNT; i++) { /* DIM-1: every dimension's edits */
        cells += s->dim[i].edits.cells;
        failed = failed || s->dim[i].edits.failed;
    }
    clock_text(s->last_tick < 0.0 ? 0.0 : s->now - s->started, t);
    put(&o, "BLOCKSMITH 2 SERVER   port %d   up %s   players %d/%d\n", s->cfg.port, t, srv_players(s),
        s->cfg.max_players);
    put(&o, "seed %lu   %s   view %d   day %d %s\n", (unsigned long)s->cfg.seed,
        s->cfg.rules.mode == GAMEMODE_CREATIVE ? "creative" : "survival", s->cfg.view, (int)s->daytime,
        s->weather.raining ? "rain" : "clear");
    put(&o, "tick %.2f ms   in %.1f KB/s   out %.1f KB/s   edits %lu (%lu refused, %lu kept)%s\n", s->tick_ms,
        s->rate_in / 1024.0f, s->rate_out / 1024.0f, s->edits_total, s->edits_refused,
        cells, failed ? "   SAVE FAILED" : "");
    put(&o, "\nSLOT NAME              PING      X     Y      Z  ONLINE    ADDRESS\n");
    for (i = 0; i < NET_SLOTS; i++) {
        const SrvConn *c = s->player[i];
        char addr[INVITE_ADDR_TEXT];

        if (!c)
            continue;
        clock_text(s->now - c->joined, t);
        invite_addr_text(c->ip, 0, addr);
        put(&o, "%3d  %-16s %4ums %6d %5d %6d  %s  %s%s\n", i, c->name, c->rtt_ms, (int)c->x, (int)c->y,
            (int)c->z, t, addr, c->dead ? "  DEAD" : "");
    }
    put(&o, "\nLOG\n");
    for (l = s->log_n > SRV_LOG_LINES ? s->log_n - SRV_LOG_LINES : 0; l < s->log_n; l++)
        put(&o, "  %s\n", s->log[l % SRV_LOG_LINES]);
    put(&o, "\nK <slot> kick  B <slot> ban  U bans  U <n> unban  I invite  O <name> admin  S save  Q quit\n");
    return o.n;
}

/* A slot by number or by name. */
static int find_slot(const Server *s, const char *arg)
{
    int i;

    while (*arg == ' ')
        arg++;
    if (isdigit((unsigned char)*arg)) {
        i = atoi(arg);
        return i >= 0 && i < NET_SLOTS && s->player[i] ? i : -1;
    }
    for (i = 0; i < NET_SLOTS; i++)
        if (s->player[i] && *arg && !strcmp(s->player[i]->name, arg))
            return i;
    return -1;
}

bool srv_admin(Server *s, const char *line, char *reply, int cap)
{
    Out o = {reply, cap, 0};
    char word = (char)toupper((unsigned char)line[0]);
    const char *arg = line[0] ? line + 1 : line;
    char name[NET_NAME_MAX + 1] = "", full[HOSTADDR_TEXT] = ""; /* full: as typed, for I */
    int slot, i;

    reply[0] = 0;
    while (*arg == ' ')
        arg++;
    {
        /* names are capitals (netname.h) */
        size_t k;

        for (k = 0; k < sizeof name - 1 && arg[k] && arg[k] != '\n' && arg[k] != '\r'; k++)
            name[k] = (char)toupper((unsigned char)arg[k]);
        name[k] = 0;
        for (k = 0; k < sizeof full - 1 && arg[k] && arg[k] != '\n' && arg[k] != '\r'; k++)
            full[k] = arg[k];
        full[k] = 0;
    }
    switch (word) {
    case 'K':
    case 'B':
        slot = find_slot(s, name);
        if (slot < 0) {
            put(&o, "no player %s\n", name);
            return false;
        }
        snprintf(name, sizeof name, "%s", s->player[slot]->name);
        if (word == 'K' ? !srv_kick(s, slot, "KICKED") : !srv_ban(s, slot)) {
            put(&o, "could not\n");
            return false;
        }
        put(&o, "%s %s\n", word == 'K' ? "kicked" : "banned", name);
        return true;
    case 'U':
        if (!name[0]) {
            for (i = 0; i < s->bans_n; i++) {
                char addr[INVITE_ADDR_TEXT];

                invite_addr_text(s->bans[i].ip, 0, addr);
                put(&o, "%3d  %-16s %s\n", i, s->bans[i].name, addr);
            }
            if (s->bans_n == 0)
                put(&o, "no bans\n");
            return true;
        }
        if (!isdigit((unsigned char)name[0]) || !srv_unban(s, atoi(name))) {
            put(&o, "no ban %s\n", name);
            return false;
        }
        put(&o, "unbanned\n");
        return true;
    case 'I':
        if (full[0])
            return invite_for(s, full, &o);
        invites(s, &o);
        return true;
    case 'S':
        put(&o, srv_save(s) ? "saved\n" : "SAVE FAILED\n");
        return true;
    case 'O': /* MP-2: O alone the admins, O NAME one made or no longer */
        return srv_op_admin(s, name, reply, cap);
    case 'Q':
        s->quit = true;
        put(&o, "saving and stopping\n");
        return true;
    case 'T': /* mp-: the world step's time and bytes out since the last T */
    {
        double secs = s->now - s->tick_at;

        put(&o, "ticks %lu  avg %.3f ms  max %.2f ms  out %.0f B/s over %.1f s\n", s->tick_n,
            s->tick_n ? s->tick_sum / (double)s->tick_n : 0.0, s->tick_max,
            secs > 0.0 ? (double)(s->bytes_out - s->tick_out_at) / secs : 0.0, secs);
        s->tick_sum = s->tick_max = 0.0;
        s->tick_n = 0;
        s->tick_out_at = s->bytes_out;
        s->tick_at = s->now;
        return true;
    }
    case 'P':
        for (i = 0; i < NET_SLOTS; i++)
            if (s->player[i])
                put(&o, "%d %s %u %d %d %d\n", i, s->player[i]->name, s->player[i]->rtt_ms, (int)s->player[i]->x,
                    (int)s->player[i]->y, (int)s->player[i]->z);
        return true;
    }
    put(&o, "K <slot or name> kick, B ban, U bans, U <n> unban, I [address] invite, O [name] admin, S save, Q quit,"
            " P players, T tick times\n");
    return false;
}
