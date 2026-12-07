#include "srv.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "creature.h"
#include "knock.h"

/* MP-1: fighting other players (srv_more.h). */

/* c's eye within reach of v's body middle (as a creature's hit, srv_use.c)? */
static bool in_reach(const SrvConn *c, const SrvConn *v)
{
    float dx = v->x - c->x, dy = (v->y + 0.9f) - (c->y + 1.6f), dz = v->z - c->z;
    float r = SRV_REACH + 1.0f;

    return dx * dx + dy * dy + dz * dz <= r * r;
}

static void hurt(Server *s, SrvConn *c, SrvConn *v)
{
    int dmg = creature_damage(c->st.held);
    NetHurt h;
    NetW w;

    memset(&h, 0, sizeof h);
    h.damage = (uint8_t)(dmg < 1 ? 1 : dmg > 255 ? 255 : dmg);
    knock_from(c->x, c->z, v->x, v->z, &h.kx, &h.kz);
    if (srv_send_begin(v, &w)) {
        net_put_hurt(&w, &h);
        srv_send_end(v, &w);
    }
    v->ex.pvp_by = c->slot + 1;
    v->ex.pvp_by_at = s->now;
}

bool srv_pvp_msg(Server *s, SrvConn *c, const uint8_t *p, int n)
{
    unsigned slot;
    SrvConn *v;

    if (!net_get_pvp(p, n, &slot))
        return false;
    v = s->player[slot];
    if (!s->ex.pvp || s->cfg.rules.mode != GAMEMODE_SURVIVAL || !v || v == c || v->dim != c->dim || c->dead ||
        v->dead || v->crossing || c->tokens < 1.0f || s->now - c->ex.pvp_at < SRV_PVP_EVERY || !in_reach(c, v))
        return true; /* not now: nothing happens */
    c->tokens -= 1.0f;
    c->ex.pvp_at = s->now;
    hurt(s, c, v);
    return true;
}

/* A player that died since the last step: by another's hand? Tell all. */
static void deaths(Server *s)
{
    int i;

    for (i = 0; i < NET_SLOTS; i++) {
        SrvConn *c = s->player[i];
        char text[NET_CHAT_MAX + 1];
        const SrvConn *by;

        if (!c)
            continue;
        if (c->dead && !c->ex.was_dead && c->ex.pvp_by > 0 && s->now - c->ex.pvp_by_at <= SRV_PVP_KILL_SECS &&
            (by = s->player[c->ex.pvp_by - 1]) != NULL) {
            snprintf(text, sizeof text, "%s WAS KILLED BY %s", c->name, by->name);
            srv_chat_all(s, NET_FROM_SERVER, text);
            srv_log(s, "%s", text);
        }
        if (c->dead && !c->ex.was_dead)
            c->ex.pvp_by = 0;
        c->ex.was_dead = c->dead;
    }
}

void srv_more_step(Server *s)
{
    deaths(s);
    srv_sleep_step(s); /* MP-3 (srv_sleep.c) */
}
