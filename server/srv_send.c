#include "srv.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "box.h"
#include "sign.h"
#include "world_coords.h"

/* mp-: what goes out to each player (srv.h), only what is near it and
 * only what changed since it was last told: the block edits of the square
 * of chunks round it, the other players, creatures and drops in range,
 * and an open chest or furnace. */

static bool in_square(const Server *s, const SrvConn *c, int cx, int cz)
{
    return c->sub && abs(cx - c->scx) <= s->cfg.view && abs(cz - c->scz) <= s->cfg.view;
}

void srv_send_cell(SrvConn *c, int x, int y, int z, int block, int state)
{
    NetCellEdit e;
    NetW w;
    int at;

    if (!srv_send_begin(c, &w))
        return;
    e.cell = (uint16_t)net_cell(block_to_local(x), y, block_to_local(z));
    e.block = (uint8_t)block;
    e.state = (uint8_t)state;
    at = net_edits_begin(&w, block_to_chunk(x), block_to_chunk(z), 0);
    net_edits_add(&w, &e);
    net_edits_end(&w, at, 1);
    srv_send_end(c, &w);
}

/* Chunk (cx, cz)'s whole edit list, the first part saying forget the old. */
static void send_chunk(Server *s, SrvConn *c, int cx, int cz)
{
    SrvChunk *ch = srv_edits_find(&srv_dim(s, c)->edits, cx, cz, false);
    int i = 0;

    while (ch && i < ch->n) {
        NetW w;
        int at, k = 0;

        if (!srv_send_begin(c, &w))
            return;
        at = net_edits_begin(&w, cx, cz, i == 0 ? NET_E_CLEAR : 0);
        while (i < ch->n && k < NET_EDIT_DOWN_MAX && net_list_room(&w, at, NET_E_ENTRY)) {
            net_edits_add(&w, &ch->e[i++]);
            k++;
        }
        net_edits_end(&w, at, k);
        srv_send_end(c, &w);
    }
}

static void forget_chunk(Server *s, SrvConn *c, int cx, int cz)
{
    SrvChunk *ch = srv_edits_find(&srv_dim(s, c)->edits, cx, cz, false);
    NetW w;

    if (ch && ch->n > 0 && srv_send_begin(c, &w)) {
        net_put_forget(&w, cx, cz);
        srv_send_end(c, &w);
    }
}

static void signs_in(Server *s, SrvConn *c, int cx, int cz)
{
    const Signs *signs = &srv_dim(s, c)->world.signs;
    int i;

    for (i = 0; i < SIGN_MAX; i++) {
        const Sign *sg = &signs->sign[i];

        if (sg->used && block_to_chunk(sg->x) == cx && block_to_chunk(sg->z) == cz) {
            Sign keep = *sg;
            char text[SIGN_TEXT_SIZE];
            NetSign m;
            NetW w;

            memset(&m, 0, sizeof m);
            m.at.x = keep.x;
            m.at.y = (uint8_t)keep.y;
            m.at.z = keep.z;
            sign_text(&keep, text);
            memcpy(m.text, text, sizeof text < sizeof m.text ? sizeof text : sizeof m.text);
            m.text[NET_SIGN_MAX] = 0;
            if (srv_send_begin(c, &w)) {
                net_put_sign(&w, NET_S_SIGN, &m);
                srv_send_end(c, &w);
            }
        }
    }
}

void srv_send_square(Server *s, SrvConn *c)
{
    int pcx = block_to_chunk((int)floorf(c->x)), pcz = block_to_chunk((int)floorf(c->z));
    int v = s->cfg.view, ox = c->scx, oz = c->scz, cx, cz;
    bool had = c->sub;

    if (had && abs(pcx - ox) <= 1 && abs(pcz - oz) <= 1)
        return;
    c->sub = true;
    c->scx = pcx;
    c->scz = pcz;
    if (had) /* the old square's chunks this one leaves out */
        for (cz = oz - v; cz <= oz + v; cz++)
            for (cx = ox - v; cx <= ox + v; cx++)
                if (!in_square(s, c, cx, cz))
                    forget_chunk(s, c, cx, cz);
    for (cz = pcz - v; cz <= pcz + v; cz++)
        for (cx = pcx - v; cx <= pcx + v; cx++)
            if (!had || abs(cx - ox) > v || abs(cz - oz) > v) {
                send_chunk(s, c, cx, cz);
                signs_in(s, c, cx, cz);
            }
}

void srv_flush_dirty(Server *s)
{
    int i, k;

    for (i = 0; i < NET_SLOTS && s->dirty_n > 0; i++) {
        SrvConn *c = s->player[i];
        int from = c ? (int)(c - s->conn) : -1;
        NetW w;
        int at = -1, count = 0, cx = 0, cz = 0;

        if (!c || !c->sub || !srv_send_begin(c, &w))
            continue;
        for (k = 0; k < s->dirty_n; k++) {
            const SrvDirty *d = &s->dirty[k];

            if (d->from == from || d->dim != c->dim || !in_square(s, c, d->cx, d->cz))
                continue;
            if (at >= 0 && (d->cx != cx || d->cz != cz || count >= NET_EDIT_DOWN_MAX ||
                            !net_list_room(&w, at, NET_E_ENTRY))) {
                net_edits_end(&w, at, count);
                at = -1;
            }
            if (at < 0) {
                at = net_edits_begin(&w, d->cx, d->cz, 0);
                count = 0;
                cx = d->cx;
                cz = d->cz;
            }
            net_edits_add(&w, &d->e);
            count++;
        }
        if (at >= 0)
            net_edits_end(&w, at, count);
        srv_send_end(c, &w);
    }
    s->dirty_n = 0;
}

void srv_send_box(SrvBox *sb, SrvConn *c, const Box *b)
{
    NetBox m;
    NetW w;
    int i;

    memset(&m, 0, sizeof m);
    m.at.x = b->x;
    m.at.y = (uint8_t)b->y;
    m.at.z = b->z;
    for (i = 0; i < NET_BOX_SLOTS; i++) {
        m.slot[i].id = (uint16_t)(b->count[i] > 0 ? b->block[i] : 0);
        m.slot[i].count = (uint16_t)(b->count[i] > 0 ? b->count[i] : 0);
    }
    m.burn = b->burn;
    m.burn_max = b->burn_max;
    m.cook = b->cook;
    if (srv_send_begin(c, &w)) {
        net_put_box(&w, &m);
        srv_send_end(c, &w);
    }
    sb->sent = m;
}

/* An open chest or furnace that changed: again at once for its slots or
 * its fire lit or out, its progress alone every SRV_BOX_TICK (the client
 * runs a furnace between, netbox.h). Gone: closed. */
static void box_refresh(Server *s, SrvConn *c, SrvBox *sb)
{
    World *wd = &srv_dim(s, c)->world;
    Box *b;
    int i;
    bool now = false;

    if (!sb->open)
        return;
    b = box_at(&wd->boxes, sb->x, sb->y, sb->z);
    if (!b || !srv_box_block(world_get(wd, sb->x, sb->y, sb->z))) {
        sb->open = false;
        return;
    }
    for (i = 0; i < NET_BOX_SLOTS && !now; i++)
        now = sb->sent.slot[i].id != (b->count[i] > 0 ? b->block[i] : 0) ||
              sb->sent.slot[i].count != (b->count[i] > 0 ? b->count[i] : 0);
    now = now || (b->burn > 0) != (sb->sent.burn > 0);
    if (now || ((b->burn != sb->sent.burn || b->cook != sb->sent.cook || b->burn_max != sb->sent.burn_max) &&
                s->now - sb->sent_at >= SRV_BOX_TICK)) {
        srv_send_box(sb, c, b);
        sb->sent_at = s->now;
    }
}

static bool far_apart(float ax, float az, float bx, float bz, float range)
{
    return (ax - bx) * (ax - bx) + (az - bz) * (az - bz) > range * range;
}

static void players_to(Server *s, SrvConn *c)
{
    NetW w;
    int at = -1, count = 0, q;

    if (!srv_send_begin(c, &w))
        return;
    for (q = 0; q < NET_SLOTS; q++) {
        const SrvConn *p = s->player[q];
        SrvSentP *sent = &c->sp[q];
        NetPEntry e;
        int32_t d[3];

        if (q == c->slot)
            continue;
        memset(&e, 0, sizeof e);
        e.slot = (uint8_t)q;
        if (!p || p->dim != c->dim || far_apart(p->x, p->z, c->x, c->z, SRV_PLAYER_RANGE)) { /* und-: below is away */
            if (!sent->seen)
                continue;
            e.mask = NET_P_GONE;
            sent->seen = false;
        } else {
            d[0] = p->st.pos.x - sent->pos.x;
            d[1] = p->st.pos.y - sent->pos.y;
            d[2] = p->st.pos.z - sent->pos.z;
            if (!sent->seen || abs(d[0]) > 32000 || abs(d[1]) > 32000 || abs(d[2]) > 32000)
                e.mask = NET_P_ABS | NET_P_LOOK | NET_P_FLAGS | NET_P_HITS | NET_P_HELD | NET_P_HEALTH;
            else
                e.mask = (uint8_t)(((d[0] | d[1] | d[2]) ? NET_P_POS : 0) |
                                   (p->st.yaw != sent->yaw || p->st.pitch != sent->pitch ? NET_P_LOOK : 0) |
                                   (p->st.flags != sent->flags ? NET_P_FLAGS : 0) |
                                   (p->st.hits != sent->hits ? NET_P_HITS : 0) |
                                   (p->st.held != sent->held ? NET_P_HELD : 0) |
                                   (p->st.health != sent->health ? NET_P_HEALTH : 0));
            if (!e.mask)
                continue;
            e.abs = p->st.pos;
            e.d[0] = (int16_t)d[0];
            e.d[1] = (int16_t)d[1];
            e.d[2] = (int16_t)d[2];
            e.yaw = p->st.yaw;
            e.pitch = p->st.pitch;
            e.flags = p->st.flags;
            e.hits = p->st.hits;
            e.held = p->st.held;
            e.health = p->st.health;
            sent->seen = true;
            sent->pos = p->st.pos;
            sent->yaw = p->st.yaw;
            sent->pitch = p->st.pitch;
            sent->flags = p->st.flags;
            sent->hits = p->st.hits;
            sent->held = p->st.held;
            sent->health = p->st.health;
        }
        if (at < 0)
            at = net_list_begin(&w, NET_S_PLAYERS, c->tick);
        net_list_player(&w, &e);
        count++;
    }
    if (at >= 0)
        net_list_end(&w, at, count);
    srv_send_end(c, &w);
}

/* One thing's entry against what c was sent of it; false if nothing to say. */
static bool thing_entry(SrvSentT *sent, bool here, int kind, int count, float x, float y, float z,
                        uint8_t yaw, uint8_t flags, NetTEntry *e)
{
    NetPos pos = {net_fix(x), net_fix(y), net_fix(z)};
    int32_t d[3] = {pos.x - sent->pos.x, pos.y - sent->pos.y, pos.z - sent->pos.z};

    if (!here) {
        if (!sent->seen)
            return false;
        e->mask = NET_T_GONE;
        sent->seen = false;
        return true;
    }
    if (!sent->seen || sent->kind != kind || sent->count != (count > 255 ? 255 : count) || /* mp-: a collar too */
        abs(d[0]) > 4 * NET_POS_ONE || abs(d[1]) > 4 * NET_POS_ONE || abs(d[2]) > 4 * NET_POS_ONE)
        e->mask = NET_T_NEW | NET_T_YAW | NET_T_FLAGS;
    else
        e->mask = (uint8_t)(((d[0] | d[1] | d[2]) ? NET_T_POS : 0) | (yaw != sent->yaw ? NET_T_YAW : 0) |
                            (flags != sent->flags ? NET_T_FLAGS : 0));
    if (!e->mask)
        return false;
    e->kind = (uint16_t)kind;
    e->count = (uint8_t)(count > 255 ? 255 : count);
    e->abs = pos;
    e->d[0] = (int16_t)d[0];
    e->d[1] = (int16_t)d[1];
    e->d[2] = (int16_t)d[2];
    e->yaw = yaw;
    e->flags = flags;
    sent->seen = true;
    sent->kind = (uint16_t)kind;
    sent->count = e->count;
    sent->pos = pos;
    sent->yaw = yaw;
    sent->flags = flags;
    return true;
}

static void things_to(Server *s, SrvConn *c, int type)
{
    bool cr = type == NET_S_CREATURES;
    int n = cr ? CREATURE_MAX : DROPPED_MAX, i, at = -1, count = 0, me = cr ? srv_owner(s, c) : -1;
    const SrvDim *dm = srv_dim(s, c);
    NetW w;

    if (!srv_send_begin(c, &w))
        return;
    for (i = 0; i < n; i++) {
        NetTEntry e;
        bool ok;

        memset(&e, 0, sizeof e);
        e.id = (uint16_t)i;
        if (cr) {
            const Creature *k = &dm->cs.c[i];
            int has;
            uint8_t flags = srv_mob_flags(k, me, &has); /* mp-: a pet's and villager's too */

            if ((c->tick & 1) && far_apart(k->x, k->z, c->x, c->z, SRV_THING_NEAR))
                continue; /* far ones at 5 Hz, near ones at 10 */
            ok = thing_entry(&c->sc[i], k->live && !far_apart(k->x, k->z, c->x, c->z, SRV_THING_RANGE),
                             k->kind, has, k->x, k->y, k->z, net_yaw(k->yaw), flags, &e);
        } else {
            const DroppedItem *d = &dm->drops.d[i];

            ok = thing_entry(&c->sd[i],
                             d->live && d->id > 0 && d->id <= NET_T_ID_MAX &&
                                 !far_apart(d->x, d->z, c->x, c->z, SRV_THING_RANGE),
                             d->id, d->count, d->x, d->y, d->z, 0, 0, &e);
        }
        if (!ok)
            continue;
        if (at >= 0 && (count >= NET_THING_MAX || !net_list_room(&w, at, NET_T_ENTRY_MAX))) {
            net_list_end(&w, at, count);
            at = -1;
        }
        if (at < 0) {
            at = net_list_begin(&w, type, c->tick);
            count = 0;
        }
        net_list_thing(&w, &e);
        count++;
    }
    if (at >= 0)
        net_list_end(&w, at, count);
    srv_send_end(c, &w);
}

void srv_send_all(Server *s)
{
    int i;

    for (i = 0; i < NET_SLOTS; i++) {
        SrvConn *c = s->player[i];

        if (!c)
            continue;
        c->tick++;
        srv_send_square(s, c);
        players_to(s, c);
        things_to(s, c, NET_S_CREATURES);
        things_to(s, c, NET_S_DROPS);
        box_refresh(s, c, &c->box[0]);
        box_refresh(s, c, &c->box[1]);
    }
}
