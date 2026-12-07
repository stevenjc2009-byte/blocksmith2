#include "netclient.h"

#include <stdio.h>
#include <string.h>

/* mp-: the multiplayer client core, what the server says (netclient.h). */

void netclient_push_event(NetClient *nc, const NetEvent *ev)
{
    if (nc->ev_n == NETC_EVENTS) {
        nc->ev_lost++;
        return;
    }
    nc->ev[(nc->ev_head + nc->ev_n) % NETC_EVENTS] = *ev;
    nc->ev_n++;
}

bool netclient_event(NetClient *nc, NetEvent *ev)
{
    if (nc->ev_n == 0)
        return false;
    *ev = nc->ev[nc->ev_head];
    nc->ev_head = (nc->ev_head + 1) % NETC_EVENTS;
    nc->ev_n--;
    return true;
}

static void push_simple(NetClient *nc, int type, int slot)
{
    NetEvent ev;

    memset(&ev, 0, sizeof ev);
    ev.type = type;
    ev.slot = slot;
    netclient_push_event(nc, &ev);
}

static void push_text(NetClient *nc, int type, int slot, const char *text)
{
    NetEvent ev;

    memset(&ev, 0, sizeof ev);
    ev.type = type;
    ev.slot = slot;
    snprintf(ev.text, sizeof ev.text, "%s", text); /* gcc 12: strncpy truncation warning */
    netclient_push_event(nc, &ev);
}

static void lerp_pos(NetClient *nc, NetLerp *l, const NetPos *p, float yaw, bool snap)
{
    netclient_lerp_to(l, nc->now, net_unfix(p->x), net_unfix(p->y), net_unfix(p->z), yaw, snap);
}

static bool on_players(NetClient *nc, const uint8_t *p, int n)
{
    NetPlayers m;
    int i;

    if (!net_get_players(p, n, &m))
        return false;
    for (i = 0; i < m.n; i++) {
        const NetPEntry *e = &m.e[i];
        NetRemote *r = &nc->remote[e->slot];
        bool first = false;

        if (e->mask & NET_P_GONE) {
            r->seen = false;
            continue;
        }
        if (e->mask & NET_P_ABS) {
            first = !r->seen;
            r->pos = e->abs;
            r->seen = true;
        } else if (!r->seen) {
            return false; /* a step from nowhere: the server lost track */
        } else if (e->mask & NET_P_POS) {
            r->pos.x += e->d[0];
            r->pos.y += e->d[1];
            r->pos.z += e->d[2];
        }
        if (e->mask & NET_P_LOOK) {
            r->yaw = e->yaw;
            r->pitch = e->pitch;
            r->pitch_f = net_unpitch(e->pitch);
        }
        if (e->mask & NET_P_FLAGS)
            r->flags = e->flags;
        if (e->mask & NET_P_HITS)
            r->hits = e->hits;
        if (e->mask & NET_P_HELD)
            r->held = e->held;
        if (e->mask & NET_P_HEALTH)
            r->health = e->health;
        if (e->mask & (NET_P_ABS | NET_P_POS | NET_P_LOOK))
            lerp_pos(nc, &r->lerp, &r->pos, net_unyaw(r->yaw), first);
    }
    return true;
}

static bool on_things(NetClient *nc, const uint8_t *p, int n, int type)
{
    NetThings m;
    NetThing *list = type == NET_S_CREATURES ? nc->creature : nc->drop;
    int cap = type == NET_S_CREATURES ? NETC_CREATURES : NETC_DROPS, i;

    if (!net_get_things(p, n, type, &m))
        return false;
    for (i = 0; i < m.n; i++) {
        const NetTEntry *e = &m.e[i];
        NetThing *t;
        bool first = false;

        if (e->id >= cap)
            return false;
        t = &list[e->id];
        if (e->mask & NET_T_GONE) {
            t->live = false;
            continue;
        }
        if (e->mask & NET_T_NEW) {
            memset(t, 0, sizeof *t);
            t->live = true;
            t->kind = e->kind;
            t->count = e->count;
            t->pos = e->abs;
            first = true;
        } else if (!t->live) {
            return false;
        } else if (e->mask & NET_T_POS) {
            t->pos.x += e->d[0];
            t->pos.y += e->d[1];
            t->pos.z += e->d[2];
        }
        if (e->mask & NET_T_YAW)
            t->yaw = e->yaw;
        if (e->mask & NET_T_FLAGS)
            t->flags = e->flags;
        if (e->mask & (NET_T_NEW | NET_T_POS | NET_T_YAW))
            lerp_pos(nc, &t->lerp, &t->pos, net_unyaw(t->yaw), first);
    }
    return true;
}

static bool on_edits(NetClient *nc, const uint8_t *p, int n)
{
    static NetEdits m; /* 4 KB: off the stack (the 3DS's is small) */
    NetChunkEdits *ce;
    NetEvent ev;
    bool whole;
    int i;

    if (!net_get_edits(p, n, &m))
        return false;
    ce = netclient_chunk_find(nc, m.cx, m.cz, true);
    if (!ce)
        return true; /* no room to keep it: the chunk shows the land as made */
    if (m.flags & NET_E_CLEAR)
        ce->n = 0;
    for (i = 0; i < m.n; i++)
        if (!netclient_chunk_put(ce, &m.e[i]))
            break; /* out of memory: keep what fitted */
    /* A whole list, or more than the events can hold: apply the chunk again. */
    whole = (m.flags & NET_E_CLEAR) || nc->ev_n + m.n > NETC_EVENTS / 2;
    memset(&ev, 0, sizeof ev);
    if (whole) {
        ev.type = NETC_EV_CHUNK;
        ev.x = m.cx;
        ev.z = m.cz;
        netclient_push_event(nc, &ev);
        return true;
    }
    for (i = 0; i < m.n; i++) {
        int lx, y, lz;

        net_uncell(m.e[i].cell, &lx, &y, &lz);
        ev.type = NETC_EV_EDIT;
        ev.x = m.cx * 16 + lx;
        ev.y = y;
        ev.z = m.cz * 16 + lz;
        ev.block = m.e[i].block;
        ev.state = m.e[i].state;
        netclient_push_event(nc, &ev);
    }
    return true;
}

static bool on_welcome(NetClient *nc, const uint8_t *p, int n)
{
    if (nc->phase != NETC_JOINING || !net_get_welcome(p, n, &nc->welcome))
        return false;
    nc->phase = NETC_PLAYING;
    nc->daytime = nc->welcome.daytime;
    nc->raining = nc->welcome.raining;
    nc->strength = nc->welcome.strength;
    nc->dim = nc->welcome.dim;
    if (nc->welcome.has_inv) {
        memcpy(nc->inv, nc->welcome.inv, sizeof nc->inv);
        memcpy(nc->inv_sent, nc->welcome.inv, sizeof nc->inv);
    }
    push_simple(nc, NETC_EV_WELCOME, nc->welcome.slot);
    return true;
}

static bool on_control(NetClient *nc, int type, const uint8_t *p, int n)
{
    NetEvent ev;
    NetW w;

    memset(&ev, 0, sizeof ev);
    switch (type) {
    case NET_S_PING: {
        uint32_t token;

        if (!net_get_ping(p, n, &token, &nc->rtt_ms))
            return false;
        netw_init(&w, nc->out + nc->out_n, NETC_OUT_CAP - nc->out_n);
        net_put_u32(&w, NET_C_PONG, token);
        if (w.err)
            return false;
        nc->out_n += w.n;
        return true;
    }
    case NET_S_REJECT: {
        NetReject m;

        if (!net_get_reject(p, n, &m))
            return false;
        nc->reject_code = m.code;
        nc->phase = NETC_CLOSED;
        push_text(nc, NETC_EV_REJECTED, 0, m.reason);
        return true;
    }
    case NET_S_KICK:
        if (!net_get_text(p, n, NET_S_KICK, ev.text, NET_REASON_MAX))
            return false;
        nc->phase = NETC_CLOSED;
        push_text(nc, NETC_EV_KICKED, 0, ev.text);
        return true;
    case NET_S_TIME:
        if (!net_get_time(p, n, &nc->daytime, &nc->raining, &nc->strength))
            return false;
        push_simple(nc, NETC_EV_TIME, 0);
        return true;
    }
    return false;
}

static bool on_other(NetClient *nc, int type, const uint8_t *p, int n)
{
    NetEvent ev;

    memset(&ev, 0, sizeof ev);
    switch (type) {
    case NET_S_ROSTER: {
        NetRoster m;
        NetRemote *r;

        if (!net_get_roster(p, n, &m))
            return false;
        r = &nc->remote[m.slot];
        if (!m.present)
            memset(r, 0, sizeof *r);
        r->present = m.present != 0;
        memcpy(r->name, m.name, sizeof r->name);
        memcpy(r->outfit, m.outfit, sizeof r->outfit);
        push_simple(nc, NETC_EV_ROSTER, m.slot);
        return true;
    }
    case NET_S_FORGET: {
        int32_t cx, cz;

        if (!net_get_forget(p, n, &cx, &cz))
            return false;
        netclient_chunk_forget(nc, cx, cz);
        ev.type = NETC_EV_FORGET;
        ev.x = cx;
        ev.z = cz;
        break;
    }
    case NET_S_CHAT: {
        NetChat m;

        if (!net_get_chat(p, n, NET_S_CHAT, &m))
            return false;
        push_text(nc, NETC_EV_CHAT, m.from, m.text);
        return true;
    }
    case NET_S_BOX:
        if (!net_get_box(p, n, &nc->box))
            return false;
        nc->box_open = true;
        nc->box_ring[nc->box_next] = nc->box; /* mp-: a double chest's two come together */
        ev.slot = nc->box_next;
        nc->box_next = (nc->box_next + 1) % NETC_BOX_RING;
        ev.type = NETC_EV_BOX;
        break;
    case NET_S_MARK: /* UI-1 */
        if (!net_get_mark(p, n, NET_S_MARK, &nc->mark_ring[nc->mark_next]))
            return false;
        ev.slot = nc->mark_next;
        nc->mark_next = (nc->mark_next + 1) % NETC_MARK_RING;
        ev.type = NETC_EV_MARK;
        break;
    case NET_S_BOX_SLOT:
        if (!net_get_box_slot(p, n, NET_S_BOX_SLOT, &ev.box_slot))
            return false;
        if (!nc->box_open)
            break; /* no box open: say nothing */
        if (ev.box_slot.at.x == nc->box.at.x && ev.box_slot.at.y == nc->box.at.y && ev.box_slot.at.z == nc->box.at.z)
            nc->box.slot[ev.box_slot.slot] = ev.box_slot.item;
        ev.type = NETC_EV_BOX_SLOT; /* mp-: or a double chest's other half's (netbox.h) */
        break;
    case NET_S_GIVE:
        if (!net_get_give(p, n, &ev.item))
            return false;
        ev.type = NETC_EV_GIVE;
        break;
    case NET_S_HURT:
        if (!net_get_hurt(p, n, &ev.hurt))
            return false;
        ev.type = NETC_EV_HURT;
        break;
    case NET_S_TELEPORT:
        if (!net_get_pos(p, n, NET_S_TELEPORT, &ev.pos))
            return false;
        ev.type = NETC_EV_TELEPORT;
        break;
    case NET_S_SIGN:
        if (!net_get_sign(p, n, NET_S_SIGN, &ev.sign))
            return false;
        ev.type = NETC_EV_SIGN;
        break;
    case NET_S_PET:
    case NET_S_TRADED: /* mp- */
        if (!net_get_mob(p, n, type, &ev.mob))
            return false;
        ev.type = type == NET_S_PET ? NETC_EV_PET : NETC_EV_TRADED;
        break;
    default:
        return false;
    }
    if (ev.type)
        netclient_push_event(nc, &ev);
    return true;
}

bool netclient_handle(NetClient *nc, const uint8_t *p, int n)
{
    int type = p[0];

    if (nc->phase == NETC_CLOSED)
        return true; /* said goodbye: ignore the rest */
    if (type == NET_S_WELCOME)
        return on_welcome(nc, p, n);
    if (type == NET_S_REJECT || type == NET_S_KICK || type == NET_S_PING || type == NET_S_TIME)
        return on_control(nc, type, p, n);
    if (nc->phase != NETC_PLAYING)
        return false; /* nothing else comes before the welcome */
    switch (type) {
    case NET_S_PLAYERS:
        return on_players(nc, p, n);
    case NET_S_CREATURES:
    case NET_S_DROPS:
        return on_things(nc, p, n, type);
    case NET_S_EDITS:
        return on_edits(nc, p, n);
    case NET_S_DIM: /* und- */
        return netclient_on_dim(nc, p, n);
    }
    return on_other(nc, type, p, n);
}

bool netclient_remote_pose(const NetClient *nc, int slot, NetPose *out)
{
    const NetRemote *r;

    if (slot < 0 || slot >= NET_SLOTS)
        return false;
    r = &nc->remote[slot];
    if (!r->present || !r->seen)
        return false;
    netclient_lerp_at(&r->lerp, nc->now, out);
    out->pitch = r->pitch_f;
    return true;
}

bool netclient_thing_pose(const NetClient *nc, const NetThing *t, NetPose *out)
{
    if (!t->live)
        return false;
    netclient_lerp_at(&t->lerp, nc->now, out);
    return true;
}
