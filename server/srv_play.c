#include "srv.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "netname.h"

/* mp-: a connection's messages (srv.h): the hello that makes it a player,
 * then its moves, chat and pongs; the rest go to srv_use.c. */

static void send_reject(SrvConn *c, int code, const char *why)
{
    NetReject r;
    NetW w;

    memset(&r, 0, sizeof r);
    r.code = (uint8_t)code;
    snprintf(r.reason, sizeof r.reason, "%s", why);
    if (srv_send_begin(c, &w)) {
        net_put_reject(&w, &r);
        srv_send_end(c, &w);
    }
    c->close = true;
}

static void send_roster(SrvConn *to, const SrvConn *of, bool present)
{
    NetRoster r;
    NetW w;

    memset(&r, 0, sizeof r);
    r.slot = (uint8_t)of->slot;
    r.present = present;
    snprintf(r.name, sizeof r.name, "%s", of->name);
    memcpy(r.outfit, of->hello.outfit, NET_OUTFIT);
    if (srv_send_begin(to, &w)) {
        net_put_roster(&w, &r);
        srv_send_end(to, &w);
    }
}

/* MP-1/2: a line from the server to one player only. */
void srv_chat_to(SrvConn *c, const char *text)
{
    NetChat m;
    NetW w;

    memset(&m, 0, sizeof m);
    m.from = NET_FROM_SERVER;
    snprintf(m.text, sizeof m.text, "%s", text);
    if (srv_send_begin(c, &w)) {
        net_put_chat(&w, NET_S_CHAT, &m);
        srv_send_end(c, &w);
    }
}

void srv_chat_all(Server *s, int from, const char *text)
{
    NetChat m;
    int i;

    memset(&m, 0, sizeof m);
    m.from = (uint8_t)from;
    snprintf(m.text, sizeof m.text, "%s", text);
    for (i = 0; i < NET_SLOTS; i++) {
        NetW w;

        if (s->player[i] && srv_send_begin(s->player[i], &w)) {
            net_put_chat(&w, NET_S_CHAT, &m);
            srv_send_end(s->player[i], &w);
        }
    }
}

static bool name_taken(void *ctx, const char *name)
{
    Server *s = ctx;
    int i;

    for (i = 0; i < NET_SLOTS; i++)
        if (s->player[i] && !strcmp(s->player[i]->name, name))
            return true;
    return false;
}

void srv_join(Server *s, SrvConn *c, const NetHello *h)
{
    const SrvSeen *seen;
    NetWelcome wm;
    NetW w;
    int i, slot = -1;

    if (h->magic != NET_MAGIC || h->version != NET_VERSION) {
        send_reject(c, NET_REJ_VERSION, "ANOTHER VERSION");
        return;
    }
    if (srv_banned(s, h->id, c->ip)) {
        srv_log(s, "banned player turned away");
        send_reject(c, NET_REJ_BANNED, "BANNED");
        return;
    }
    for (i = 0; i < NET_SLOTS; i++) /* the same player again: the old connection goes */
        if (s->player[i] && !memcmp(s->player[i]->hello.id, h->id, NET_ID_BYTES))
            srv_kick(s, i, "JOINED AGAIN");
    if (srv_players(s) >= s->cfg.max_players) {
        send_reject(c, NET_REJ_FULL, "SERVER FULL");
        return;
    }
    for (i = 0; i < NET_SLOTS && slot < 0; i++)
        if (!s->player[i])
            slot = i;
    c->hello = *h;
    netname_unique(h->name, name_taken, s, c->name);
    c->slot = slot;
    c->joined = s->now;
    seen = srv_seen(s, h->id, false);
    memset(&c->st, 0, sizeof c->st);
    c->dim = UNDER_OVER;
    if (seen && seen->y > 0.0f) {
        c->dim = seen->dim == UNDER_BELOW ? UNDER_BELOW : UNDER_OVER; /* und-: back in the world it left */
        c->x = seen->x;
        c->y = seen->y;
        c->z = seen->z;
        c->st.yaw = seen->yaw;
        memcpy(c->inv, seen->inv, sizeof c->inv);
    } else {
        c->x = (float)s->spawn_x + 0.5f;
        c->z = (float)s->spawn_z + 0.5f;
        c->y = (float)srv_spawn_y(s, s->spawn_x, s->spawn_z);
    }
    c->st.pos.x = net_fix(c->x);
    c->st.pos.y = net_fix(c->y);
    c->st.pos.z = net_fix(c->z);
    c->st.health = 20;
    c->st_at = s->now;
    c->tokens = SRV_EDIT_BURST;
    c->tele = true; /* its moves count once one comes from where it was put */
    c->tele_x = c->x;
    c->tele_y = c->y;
    c->tele_z = c->z;
    c->tele_at = s->now;
    c->pong_at = s->now;
    c->crossing = false;
    under_timer_init(&c->rift);
    c->rift.armed = false; /* und-: joined standing in a rift: out of it first (as a load) */
    monsters_init(&c->mon, s->cfg.seed ^ (0x9E3779B9u * (uint32_t)(slot + 1)));
    farm_clock_init(&c->farm, s->cfg.seed ^ (0x85EBCA6Bu * (uint32_t)(slot + 1)));
    s->player[slot] = c;
    c->phase = SRV_PLAYING;

    memset(&wm, 0, sizeof wm);
    wm.slot = (uint8_t)slot;
    snprintf(wm.name, sizeof wm.name, "%s", c->name);
    wm.seed = s->cfg.seed;
    wm.mode = (uint8_t)s->cfg.rules.mode;
    wm.death = (uint8_t)s->cfg.rules.death;
    wm.view = (uint8_t)(s->cfg.view - 1); /* loads stay inside the square edits are sent for */
    wm.daytime = (uint32_t)(s->daytime * 65536.0f);
    wm.raining = s->weather.raining;
    wm.strength = (uint8_t)(s->weather.strength * 255.0f + 0.5f);
    wm.pos = c->st.pos;
    wm.yaw = c->st.yaw;
    wm.gen_crc = s->gen_crc;
    wm.has_inv = seen != NULL;
    memcpy(wm.inv, c->inv, sizeof wm.inv);
    snprintf(wm.motd, sizeof wm.motd, "%s", s->cfg.motd);
    wm.dim = (uint8_t)c->dim;
    if (srv_send_begin(c, &w)) {
        net_put_welcome(&w, &wm);
        srv_send_end(c, &w);
    }
    for (i = 0; i < NET_SLOTS; i++)
        if (s->player[i] && s->player[i] != c) {
            send_roster(c, s->player[i], true);
            send_roster(s->player[i], c, true);
        }
    {
        char text[NET_CHAT_MAX + 1];

        snprintf(text, sizeof text, "%s JOINED", c->name);
        srv_chat_all(s, NET_FROM_SERVER, text);
    }
    srv_log(s, "%s joined (slot %d)", c->name, slot);
    srv_sim_load(srv_dim(s, c));
    srv_send_square(s, c);
    srv_mark_join(s, c); /* UI-1: its waypoints and the others' shared ones */
}

void srv_leave(Server *s, SrvConn *c)
{
    char text[NET_CHAT_MAX + 1];
    int i;

    srv_keep(s, c);
    s->player[c->slot] = NULL;
    c->phase = SRV_HELLO;
    c->close = true;
    for (i = 0; i < NET_SLOTS; i++) {
        SrvConn *o = s->player[i];
        NetPEntry e;
        NetW w;

        if (!o)
            continue;
        send_roster(o, c, false);
        if (!o->sp[c->slot].seen)
            continue;
        o->sp[c->slot].seen = false; /* gone now, before the slot is used again */
        memset(&e, 0, sizeof e);
        e.slot = (uint8_t)c->slot;
        e.mask = NET_P_GONE;
        if (srv_send_begin(o, &w)) {
            int at = net_list_begin(&w, NET_S_PLAYERS, o->tick);

            net_list_player(&w, &e);
            net_list_end(&w, at, 1);
            srv_send_end(o, &w);
        }
    }
    snprintf(text, sizeof text, "%s LEFT", c->name);
    srv_chat_all(s, NET_FROM_SERVER, text);
}

static float dist3(float ax, float ay, float az, float bx, float by, float bz)
{
    return sqrtf((ax - bx) * (ax - bx) + (ay - by) * (ay - by) + (az - bz) * (az - bz));
}

void srv_teleport(Server *s, SrvConn *c)
{
    NetPos pos = {net_fix(c->x), net_fix(c->y), net_fix(c->z)};
    NetW w;

    c->tele = true;
    c->tele_x = c->x;
    c->tele_y = c->y;
    c->tele_z = c->z;
    c->tele_at = s->now;
    if (srv_send_begin(c, &w)) {
        net_put_pos(&w, NET_S_TELEPORT, &pos);
        srv_send_end(c, &w);
    }
}

/* Does the move of (side, up, down) blocks, dt seconds after the last, fit
 * the player's buckets (srv.h)? If so, they are spent. */
static bool move_ok(SrvConn *c, uint8_t flags, float dt, float side, float up, float down)
{
    float rate[3] = { ((flags | c->st.flags) & NET_F_RIDE) ? SRV_RIDE_MAX : SRV_FOOT_MAX, SRV_RISE_MAX,
                      SRV_FALL_MAX };
    float move[3] = { side, up, down }, spent[3];
    int i;

    for (i = 0; i < 3; i++) {
        spent[i] = c->spent[i] + move[i] - rate[i] * dt; /* what is over the limit, so far */
        spent[i] = spent[i] > 0.0f ? spent[i] : 0.0f;
        if (spent[i] > rate[i] * SRV_MOVE_LAG + SRV_MOVE_SLACK)
            return false;
    }
    memcpy(c->spent, spent, sizeof spent);
    return true;
}

static void on_state(Server *s, SrvConn *c, const NetState *st)
{
    float x = net_unfix(st->pos.x), y = net_unfix(st->pos.y), z = net_unfix(st->pos.z);
    float dy = y - c->y;
    bool respawn = (st->flags & NET_F_RESPAWN) && c->dead;

    if ((int16_t)(st->seq - c->st.seq) <= 0)
        return; /* an old one */
    if (c->tele && !respawn && dist3(x, y, z, c->tele_x, c->tele_y, c->tele_z) > 3.0f) {
        if (s->now - c->tele_at > 3.0)
            srv_teleport(s, c);
        return; /* not back yet */
    }
    if (respawn) {
        memset(c->spent, 0, sizeof c->spent);
    } else if (!move_ok(c, st->flags, (float)(s->now - c->st_at), hypotf(x - c->x, z - c->z),
                        dy > 0.0f ? dy : 0.0f, dy < 0.0f ? -dy : 0.0f)) {
        srv_teleport(s, c); /* too fast: back to where it was */
        return;
    }
    c->st = *st;
    c->st.flags &= (uint8_t)~NET_F_RESPAWN;
    c->st_at = s->now;
    c->x = x;
    c->y = y;
    c->z = z;
    c->dead = (st->flags & NET_F_DEAD) != 0;
    c->tele = false;
}

static void on_chat(Server *s, SrvConn *c, const NetChat *m)
{
    char clean[NET_CHAT_MAX + 1];

    if (c->tokens < 4.0f)
        return;
    c->tokens -= 4.0f;
    netname_chat(m->text, clean);
    if (!clean[0] || srv_cmd(s, c, clean)) /* MP-2: a command, answered to it only */
        return;
    srv_log(s, "<%s> %.40s", c->name, clean);
    srv_chat_all(s, c->slot, clean);
}

bool srv_handle(Server *s, SrvConn *c, const uint8_t *p, int n)
{
    union {
        NetHello hello;
        NetState state;
        NetCell cells[NET_EDIT_UP_MAX];
        NetChat chat;
    } u;
    uint32_t token;
    int k;

    if (c->phase == SRV_HELLO) {
        if (p[0] != NET_C_HELLO || !net_get_hello(p, n, &u.hello))
            return false;
        srv_join(s, c, &u.hello);
        return true;
    }
    if (c->crossing && p[0] != NET_C_CHAT && p[0] != NET_C_PONG && p[0] != NET_C_BYE && p[0] != NET_C_DIM &&
        p[0] != NET_C_INV)
        return true; /* und-: meant for the world it left (srv_under.c) */
    switch (p[0]) {
    case NET_C_DIM:
        return srv_under_msg(s, c, p, n);
    case NET_C_STATE:
        if (!net_get_state(p, n, &u.state))
            return false;
        on_state(s, c, &u.state);
        return true;
    case NET_C_EDIT:
        if (!net_get_edit(p, n, u.cells, &k))
            return false;
        srv_edit(s, c, u.cells, k);
        return true;
    case NET_C_CHAT:
        if (!net_get_chat(p, n, NET_C_CHAT, &u.chat))
            return false;
        on_chat(s, c, &u.chat);
        return true;
    case NET_C_PONG:
        if (!net_get_u32(p, n, NET_C_PONG, &token))
            return false;
        c->pong_at = s->now; /* any answer: it is there */
        if (token == c->ping_token && c->ping_at > 0.0)
            c->rtt_ms = (unsigned)((s->now - c->ping_at) * 1000.0 + 0.5);
        return true;
    case NET_C_BYE:
        srv_drop_conn(s, c, "QUIT");
        return true;
    case NET_C_PVP: /* MP-1 */
        return srv_pvp_msg(s, c, p, n);
    case NET_C_MARK: /* UI-1 */
        return srv_mark_msg(s, c, p, n);
    }
    return srv_use(s, c, p, n);
}
