#include "srv.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "net_gen.h"
#include "sky.h"
#include "terrain.h"

/* mp-: the server's connections, its clock and the admin's keys (srv.h).
 * Bytes in go through a NetRx into whole frames for srv_handle(); bytes
 * out are gathered in each connection's own buffer until the socket
 * takes them. */

SrvConn *srv_conn(Server *s, int id)
{
    return id >= 0 && id < SRV_CONNS && s->conn[id].phase != SRV_FREE ? &s->conn[id] : NULL;
}

void srv_log(Server *s, const char *fmt, ...)
{
    va_list ap;
    char *line = s->log[s->log_n % SRV_LOG_LINES];

    va_start(ap, fmt);
    vsnprintf(line, SRV_LOG_LEN, fmt, ap);
    va_end(ap);
    s->log_n++;
    if (s->echo) {
        printf("bs2server: %s\n", line);
        fflush(stdout);
    }
}

int srv_players(const Server *s)
{
    int i, n = 0;

    for (i = 0; i < NET_SLOTS; i++)
        n += s->player[i] != NULL;
    return n;
}

bool srv_init(Server *s, const SrvConfig *cfg)
{
    char path[260];
    long n;
    void *old;

    memset(s, 0, sizeof *s);
    s->cfg = *cfg;
    s->dirty_from = -1;
    s->ex.pvp = cfg->pvp; /* MP-1 */
    if (!srv_mkdir(cfg->dir) || !srv_dims_init(s))
        return false;
    mech_set_diff((MechDiff)cfg->diff); /* MECH-1/27 */
    mech_set_rules_off(cfg->rules_off);
    weather_init(&s->weather, cfg->seed);
    s->daytime = SKY_NEW_WORLD;
    if (!srv_world_read(s)) {
        snprintf(path, sizeof path, "%s/world.dat", cfg->dir);
        if ((old = srv_read_file(path, &n)) != NULL) { /* there, but damaged: never written over */
            free(old);
            fprintf(stderr, "bs2server: %s is damaged\n", path);
            srv_dims_free(s);
            return false;
        }
    }
    if (!srv_dims_open(s)) { /* und-: the one below's, damaged */
        srv_dims_free(s);
        return false;
    }
    srv_bans_read(s);
    srv_more_read(s); /* MP-2: ops.txt, homes.txt */
    terrain_find_spawn(s->cfg.seed, &s->spawn_x, &s->spawn_z);
    s->gen_crc = net_gen_crc(s->cfg.seed);
    s->last_tick = -1.0;
    s->ping_left = SRV_PING_EVERY;
    s->time_left = SRV_TIME_EVERY;
    s->save_left = SRV_SAVE_EVERY;
    if (!srv_seed_keep(s))
        srv_log(s, "could not write the seed into server.cfg");
    srv_log(s, "world %s, seed %lu, port %d", s->cfg.dir, (unsigned long)s->cfg.seed, s->cfg.port);
    return true;
}

void srv_free(Server *s)
{
    int i;

    for (i = 0; i < SRV_CONNS; i++)
        free(s->conn[i].out);
    srv_dims_free(s);
    free(s->seen);
    s->seen = NULL;
}

int srv_accept(Server *s, uint32_t ip, double now)
{
    int i, from_ip = 0, free_at = -1;

    if (now > s->now)
        s->now = now; /* its clock, before any tick */
    for (i = 0; i < SRV_CONNS; i++) {
        if (s->conn[i].phase == SRV_FREE) {
            if (free_at < 0)
                free_at = i;
        } else if (s->conn[i].ip == ip && !s->conn[i].proxy) {
            from_ip++;
        }
    }
    if (free_at < 0 || (!srv_loopback(ip) && from_ip >= SRV_PER_IP) || srv_banned(s, NULL, ip))
        return -1;
    {
        SrvConn *c = &s->conn[free_at];
        uint8_t *out = c->out ? c->out : malloc(SRV_OUT_CAP);

        if (!out)
            return -1;
        memset(c, 0, sizeof *c);
        c->out = out;
        c->phase = SRV_HELLO;
        c->ip = ip;
        c->since = now;
        c->proxy = s->cfg.proxy_protocol && srv_loopback(ip); /* only a local tunnel is believed */
        c->slot = -1;
        netrx_init(&c->rx);
    }
    return free_at;
}

void srv_input(Server *s, int id, const uint8_t *data, int n)
{
    SrvConn *c = srv_conn(s, id);

    if (!c)
        return;
    c->bytes_in += (unsigned long)n;
    s->bytes_in += (unsigned long)n;
    if (c->proxy && !c->close && !srv_proxy_take(s, c, &data, &n))
        return;
    while (n > 0 && !c->close) {
        int k = netrx_push(&c->rx, data, n), len;
        const uint8_t *p;

        data += k;
        n -= k;
        while (!c->close && (len = netrx_frame(&c->rx, &p)) > 0) {
            if (!srv_handle(s, c, p, len)) {
                srv_drop_conn(s, c, "BAD MESSAGE");
                return;
            }
            netrx_pop(&c->rx);
        }
        if (c->rx.bad) {
            srv_drop_conn(s, c, "BAD STREAM");
            return;
        }
    }
}

void srv_drop_conn(Server *s, SrvConn *c, const char *why)
{
    if (c->phase == SRV_PLAYING) {
        srv_log(s, "%s left: %s", c->name, why);
        srv_leave(s, c);
    }
    c->close = true;
}

void srv_closed(Server *s, int id)
{
    SrvConn *c = srv_conn(s, id);

    if (!c)
        return;
    if (c->phase == SRV_PLAYING)
        srv_drop_conn(s, c, "CONNECTION CLOSED");
    c->phase = SRV_FREE;
    c->out_n = 0;
}

int srv_output(Server *s, int id, const uint8_t **data)
{
    SrvConn *c = srv_conn(s, id);

    if (!c)
        return 0;
    *data = c->out;
    return c->out_n;
}

void srv_sent(Server *s, int id, int k)
{
    SrvConn *c = srv_conn(s, id);

    if (!c || k <= 0 || k > c->out_n)
        return;
    memmove(c->out, c->out + k, (size_t)(c->out_n - k));
    c->out_n -= k;
    c->bytes_out += (unsigned long)k;
    s->bytes_out += (unsigned long)k;
}

bool srv_closing(const Server *s, int id)
{
    return id >= 0 && id < SRV_CONNS && s->conn[id].phase != SRV_FREE && s->conn[id].close;
}

bool srv_send_begin(SrvConn *c, NetW *w)
{
    netw_init(w, c->out + c->out_n, SRV_OUT_CAP - c->out_n);
    return !c->close && !c->broken;
}

void srv_send_end(SrvConn *c, const NetW *w)
{
    if (c->close || c->broken)
        return;
    if (w->err)
        c->broken = true; /* this far behind: it goes at the next tick */
    else
        c->out_n += w->n;
}

static void pings(Server *s)
{
    int i;

    for (i = 0; i < NET_SLOTS; i++) {
        SrvConn *c = s->player[i];
        NetW w;

        if (!c)
            continue;
        if (s->now - c->pong_at > SRV_QUIET_WAIT) {
            srv_drop_conn(s, c, "NOT ANSWERING");
            continue;
        }
        c->ping_token = ++s->ping_next;
        c->ping_at = s->now;
        if (srv_send_begin(c, &w)) {
            net_put_ping(&w, c->ping_token, c->rtt_ms);
            srv_send_end(c, &w);
        }
    }
}

void srv_times(Server *s)
{
    int i;

    for (i = 0; i < NET_SLOTS; i++) {
        SrvConn *c = s->player[i];
        NetW w;

        if (c && srv_send_begin(c, &w)) {
            net_put_time(&w, (uint32_t)(s->daytime * 65536.0f), s->weather.raining,
                         (unsigned)(s->weather.strength * 255.0f + 0.5f));
            srv_send_end(c, &w);
        }
    }
}

/* Count a clock down by dt: true (and wound up again) when it runs out. */
static bool due(double *left, double dt, double every)
{
    *left -= dt;
    if (*left > 0.0)
        return false;
    *left += every;
    if (*left <= 0.0)
        *left = every;
    return true;
}

void srv_tick(Server *s, double now)
{
    double dt = s->last_tick < 0.0 ? 0.0 : now - s->last_tick;
    int i, steps = 0;

    if (dt < 0.0)
        dt = 0.0;
    if (dt > 1.0)
        dt = 1.0;
    if (s->last_tick < 0.0)
        s->started = s->tick_at = now;
    s->last_tick = now;
    s->now = now;
    for (i = 0; i < SRV_CONNS; i++) {
        SrvConn *c = &s->conn[i];

        if (c->phase == SRV_FREE || c->close)
            continue;
        if (c->broken)
            srv_drop_conn(s, c, "TOO SLOW");
        else if (c->phase == SRV_HELLO && now - c->since > SRV_HELLO_WAIT)
            srv_drop_conn(s, c, "NO HELLO");
    }
    s->step_left += dt;
    while (s->step_left >= SRV_TICK && steps < 4) {
        srv_sim_step(s, SRV_TICK);
        s->step_left -= SRV_TICK;
        steps++;
    }
    if (s->step_left >= SRV_TICK) /* far behind: let the time go */
        s->step_left = 0.0;
    srv_more_step(s); /* the v0.4.0 picks (srv_more.h) */
    srv_flush_dirty(s);
    if (due(&s->send_left, dt, SRV_SEND_EVERY))
        srv_send_all(s);
    if (due(&s->ping_left, dt, SRV_PING_EVERY))
        pings(s);
    if (due(&s->time_left, dt, SRV_TIME_EVERY))
        srv_times(s);
    if (due(&s->save_left, dt, SRV_SAVE_EVERY))
        srv_save(s);
    if (due(&s->rate_left, dt, 1.0)) {
        s->rate_in = (float)(s->bytes_in - s->rate_in_at);
        s->rate_out = (float)(s->bytes_out - s->rate_out_at);
        s->rate_in_at = s->bytes_in;
        s->rate_out_at = s->bytes_out;
    }
}

bool srv_kick(Server *s, int slot, const char *why)
{
    SrvConn *c = slot >= 0 && slot < NET_SLOTS ? s->player[slot] : NULL;
    NetW w;

    if (!c)
        return false;
    if (srv_send_begin(c, &w)) {
        net_put_text(&w, NET_S_KICK, why, NET_REASON_MAX);
        srv_send_end(c, &w);
    }
    srv_log(s, "kicked %s", c->name);
    srv_drop_conn(s, c, why);
    return true;
}

bool srv_ban(Server *s, int slot)
{
    SrvConn *c = slot >= 0 && slot < NET_SLOTS ? s->player[slot] : NULL;
    SrvBan *b;

    if (!c || s->bans_n >= SRV_BANS_MAX)
        return false;
    b = &s->bans[s->bans_n++];
    memcpy(b->id, c->hello.id, NET_ID_BYTES);
    b->ip = srv_loopback(c->ip) ? 0 : c->ip; /* a tunnel's address is everyone's: the id bans */
    snprintf(b->name, sizeof b->name, "%s", c->name);
    if (!srv_bans_write(s))
        srv_log(s, "could not write bans.txt");
    srv_log(s, "banned %s", c->name);
    return srv_kick(s, slot, "BANNED");
}

bool srv_unban(Server *s, int index)
{
    if (index < 0 || index >= s->bans_n)
        return false;
    srv_log(s, "unbanned %s", s->bans[index].name);
    memmove(&s->bans[index], &s->bans[index + 1], (size_t)(s->bans_n - index - 1) * sizeof s->bans[0]);
    s->bans_n--;
    return srv_bans_write(s);
}

bool srv_save(Server *s)
{
    int i;
    bool ok;

    for (i = 0; i < NET_SLOTS; i++)
        if (s->player[i])
            srv_keep(s, s->player[i]);
    ok = true;
    for (i = 0; i < DIM_COUNT; i++) /* DIM-1 */
        ok = srv_edits_save(&s->dim[i].edits) && ok;
    ok = srv_world_write(s) && ok;
    ok = srv_under_write(s) && ok; /* und- */
    ok = srv_more_save(s) && ok; /* MP-2: homes.txt */
    ok = srv_claims_save(s) && ok; /* MP-5 */
    ok = srv_marks_save(s) && ok; /* UI-1 */
    srv_log(s, ok ? "saved" : "SAVE FAILED");
    return ok;
}
