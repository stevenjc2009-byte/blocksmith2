#include <string.h>

#include "net_msg.h"
#include "net_msg_in.h"
#include "dim.h" /* DIM-1: DIM_COUNT */

/* mp-: the multiplayer messages, part two: the roster, boxes, the bag,
 * drops, signs, time and the rest (net_msg.h). */

/* A cell: x and z inside +-2^25 blocks, y any byte (checked by the user
 * against the world's height). */
static void put_at(NetW *w, const NetAt *a)
{
    netw_i32(w, a->x);
    netw_u8(w, a->y);
    netw_i32(w, a->z);
}

static bool get_at(NetR *r, NetAt *a)
{
    a->x = netr_i32(r);
    a->y = (uint8_t)netr_u8(r);
    a->z = netr_i32(r);
    if (!r->err && (a->x > (1 << 25) || a->x < -(1 << 25) || a->z > (1 << 25) || a->z < -(1 << 25)))
        r->err = true;
    return !r->err;
}

static void put_slot(NetW *w, const NetSlot *s)
{
    netw_u16(w, s->id);
    netw_u16(w, s->count);
}

bool net_put_roster(NetW *w, const NetRoster *m)
{
    int s = net_frame_begin(w, NET_S_ROSTER);

    netw_u8(w, m->slot);
    netw_u8(w, m->present ? 1 : 0);
    netw_str(w, m->name, NET_NAME_MAX);
    netw_bytes(w, m->outfit, NET_OUTFIT);
    return net_frame_end(w, s);
}

bool net_get_roster(const uint8_t *p, int n, NetRoster *m)
{
    NetR r;

    memset(m, 0, sizeof *m);
    if (!net_msg_open(&r, p, n, NET_S_ROSTER))
        return false;
    m->slot = (uint8_t)netr_u8(&r);
    m->present = (uint8_t)netr_u8(&r);
    netr_str(&r, m->name, NET_NAME_MAX);
    netr_bytes(&r, m->outfit, NET_OUTFIT);
    return !r.err && m->slot < NET_SLOTS && m->present <= 1;
}

bool net_put_at(NetW *w, int type, const NetAt *at)
{
    int s = net_frame_begin(w, type);

    put_at(w, at);
    return net_frame_end(w, s);
}

bool net_get_at(const uint8_t *p, int n, int type, NetAt *at)
{
    NetR r;

    return net_msg_open(&r, p, n, type) && get_at(&r, at);
}

bool net_put_box_slot(NetW *w, int type, const NetBoxSlot *m)
{
    int s = net_frame_begin(w, type);

    put_at(w, &m->at);
    netw_u8(w, m->slot);
    put_slot(w, &m->item);
    return net_frame_end(w, s);
}

bool net_get_box_slot(const uint8_t *p, int n, int type, NetBoxSlot *m)
{
    NetR r;

    memset(m, 0, sizeof *m);
    if ((type != NET_C_BOX_SLOT && type != NET_S_BOX_SLOT) || !net_msg_open(&r, p, n, type))
        return false;
    get_at(&r, &m->at);
    m->slot = (uint8_t)netr_u8(&r);
    net_msg_get_slot(&r, &m->item);
    return !r.err && m->slot < NET_BOX_SLOTS;
}

bool net_put_box(NetW *w, const NetBox *m)
{
    int s = net_frame_begin(w, NET_S_BOX), i;

    put_at(w, &m->at);
    for (i = 0; i < NET_BOX_SLOTS; i++)
        put_slot(w, &m->slot[i]);
    netw_i32(w, m->burn);
    netw_i32(w, m->burn_max);
    netw_i32(w, m->cook);
    return net_frame_end(w, s);
}

bool net_get_box(const uint8_t *p, int n, NetBox *m)
{
    NetR r;
    int i;

    memset(m, 0, sizeof *m);
    if (!net_msg_open(&r, p, n, NET_S_BOX))
        return false;
    get_at(&r, &m->at);
    for (i = 0; i < NET_BOX_SLOTS && !r.err; i++)
        net_msg_get_slot(&r, &m->slot[i]);
    m->burn = netr_i32(&r);
    m->burn_max = netr_i32(&r);
    m->cook = netr_i32(&r);
    return !r.err && m->burn >= 0 && m->burn_max >= 0 && m->cook >= 0;
}

bool net_put_inv(NetW *w, const NetSlot inv[NET_INV_SLOTS])
{
    int s = net_frame_begin(w, NET_C_INV), i;

    for (i = 0; i < NET_INV_SLOTS; i++)
        put_slot(w, &inv[i]);
    return net_frame_end(w, s);
}

bool net_get_inv(const uint8_t *p, int n, NetSlot inv[NET_INV_SLOTS])
{
    NetR r;
    int i;

    if (!net_msg_open(&r, p, n, NET_C_INV))
        return false;
    for (i = 0; i < NET_INV_SLOTS && !r.err; i++)
        net_msg_get_slot(&r, &inv[i]);
    return !r.err;
}

bool net_put_hit(NetW *w, unsigned creature)
{
    int s = net_frame_begin(w, NET_C_HIT);

    netw_u16(w, creature);
    return net_frame_end(w, s);
}

bool net_get_hit(const uint8_t *p, int n, unsigned *creature)
{
    NetR r;

    if (!net_msg_open(&r, p, n, NET_C_HIT))
        return false;
    *creature = netr_u16(&r);
    return !r.err;
}

bool net_put_drop(NetW *w, const NetDrop *m)
{
    int s = net_frame_begin(w, NET_C_DROP);

    netw_u16(w, m->item);
    netw_u8(w, m->count);
    net_msg_put_pos(w, &m->pos);
    return net_frame_end(w, s);
}

bool net_get_drop(const uint8_t *p, int n, NetDrop *m)
{
    NetR r;

    memset(m, 0, sizeof *m);
    if (!net_msg_open(&r, p, n, NET_C_DROP))
        return false;
    m->item = (uint16_t)netr_u16(&r);
    m->count = (uint8_t)netr_u8(&r);
    net_msg_get_pos(&r, &m->pos);
    return !r.err && m->item >= 1 && m->item <= NET_ITEM_MAX && m->count >= 1;
}

bool net_put_sign(NetW *w, int type, const NetSign *m)
{
    int s = net_frame_begin(w, type);

    put_at(w, &m->at);
    netw_str(w, m->text, NET_SIGN_MAX);
    return net_frame_end(w, s);
}

bool net_get_sign(const uint8_t *p, int n, int type, NetSign *m)
{
    NetR r;

    memset(m, 0, sizeof *m);
    if ((type != NET_C_SIGN && type != NET_S_SIGN) || !net_msg_open(&r, p, n, type))
        return false;
    get_at(&r, &m->at);
    netr_str(&r, m->text, NET_SIGN_MAX);
    return !r.err;
}

bool net_put_time(NetW *w, uint32_t daytime, unsigned raining, unsigned strength)
{
    int s = net_frame_begin(w, NET_S_TIME);

    netw_u32(w, daytime);
    netw_u8(w, raining ? 1 : 0);
    netw_u8(w, strength > 255 ? 255 : strength);
    return net_frame_end(w, s);
}

bool net_get_time(const uint8_t *p, int n, uint32_t *daytime, unsigned *raining, unsigned *strength)
{
    NetR r;

    if (!net_msg_open(&r, p, n, NET_S_TIME))
        return false;
    *daytime = netr_u32(&r);
    *raining = netr_u8(&r);
    *strength = netr_u8(&r);
    return !r.err && *raining <= 1;
}

bool net_put_give(NetW *w, const NetSlot *g)
{
    int s = net_frame_begin(w, NET_S_GIVE);

    put_slot(w, g);
    return net_frame_end(w, s);
}

bool net_get_give(const uint8_t *p, int n, NetSlot *g)
{
    NetR r;

    return net_msg_open(&r, p, n, NET_S_GIVE) && net_msg_get_slot(&r, g) && g->id != 0;
}

bool net_put_hurt(NetW *w, const NetHurt *m)
{
    int s = net_frame_begin(w, NET_S_HURT);

    netw_u8(w, m->damage);
    netw_u8(w, (uint8_t)m->kx);
    netw_u8(w, (uint8_t)m->kz);
    return net_frame_end(w, s);
}

bool net_get_hurt(const uint8_t *p, int n, NetHurt *m)
{
    NetR r;

    if (!net_msg_open(&r, p, n, NET_S_HURT))
        return false;
    m->damage = (uint8_t)netr_u8(&r);
    m->kx = (int8_t)netr_i8(&r);
    m->kz = (int8_t)netr_i8(&r);
    return !r.err;
}

bool net_put_pos(NetW *w, int type, const NetPos *pos)
{
    int s = net_frame_begin(w, type);

    net_msg_put_pos(w, pos);
    return net_frame_end(w, s);
}

bool net_get_pos(const uint8_t *p, int n, int type, NetPos *pos)
{
    NetR r;

    return net_msg_open(&r, p, n, type) && net_msg_get_pos(&r, pos);
}

bool net_put_forget(NetW *w, int32_t cx, int32_t cz)
{
    int s = net_frame_begin(w, NET_S_FORGET);

    netw_i32(w, cx);
    netw_i32(w, cz);
    return net_frame_end(w, s);
}

bool net_get_forget(const uint8_t *p, int n, int32_t *cx, int32_t *cz)
{
    NetR r;

    if (!net_msg_open(&r, p, n, NET_S_FORGET))
        return false;
    *cx = netr_i32(&r);
    *cz = netr_i32(&r);
    return !r.err;
}

/* mp-: USE, TRADE, PET, TRADED: the same fields each. */
static bool mob_type(int type)
{
    return type == NET_C_USE || type == NET_C_TRADE || type == NET_S_PET || type == NET_S_TRADED;
}

bool net_put_mob(NetW *w, int type, const NetMob *m)
{
    int s;

    if (!mob_type(type) || m->held > NET_ITEM_MAX || m->job > 15 || m->offer > 15 || m->result > 15) {
        w->err = true;
        return false;
    }
    s = net_frame_begin(w, type);
    netw_u16(w, m->creature);
    netw_u16(w, m->held);
    netw_u8(w, (uint8_t)(m->job | m->offer << 4));
    netw_u8(w, m->result);
    return net_frame_end(w, s);
}

bool net_get_mob(const uint8_t *p, int n, int type, NetMob *m)
{
    NetR r;
    unsigned b;

    if (!mob_type(type) || !net_msg_open(&r, p, n, type))
        return false;
    m->creature = netr_u16(&r);
    m->held = netr_u16(&r);
    b = netr_u8(&r);
    m->job = (uint8_t)(b & 15);
    m->offer = (uint8_t)(b >> 4);
    m->result = netr_u8(&r);
    return !r.err && m->held <= NET_ITEM_MAX && m->result <= 15;
}

bool net_put_reject(NetW *w, const NetReject *m)
{
    int s = net_frame_begin(w, NET_S_REJECT);

    netw_u8(w, m->code);
    netw_str(w, m->reason, NET_REASON_MAX);
    return net_frame_end(w, s);
}

bool net_get_reject(const uint8_t *p, int n, NetReject *m)
{
    NetR r;

    memset(m, 0, sizeof *m);
    if (!net_msg_open(&r, p, n, NET_S_REJECT))
        return false;
    m->code = (uint8_t)netr_u8(&r);
    netr_str(&r, m->reason, NET_REASON_MAX);
    return !r.err;
}

/* und-: S_DIM carries the feet, C_DIM the world alone. */
bool net_put_dim(NetW *w, int type, const NetDim *m)
{
    int s;

    if ((type != NET_C_DIM && type != NET_S_DIM) || m->dim >= DIM_COUNT) {
        w->err = true;
        return false;
    }
    s = net_frame_begin(w, type);
    netw_u8(w, m->dim);
    if (type == NET_S_DIM)
        net_msg_put_pos(w, &m->pos);
    return net_frame_end(w, s);
}

bool net_get_dim(const uint8_t *p, int n, int type, NetDim *m)
{
    NetR r;

    memset(m, 0, sizeof *m);
    if ((type != NET_C_DIM && type != NET_S_DIM) || !net_msg_open(&r, p, n, type))
        return false;
    m->dim = (uint8_t)netr_u8(&r);
    if (type == NET_S_DIM)
        net_msg_get_pos(&r, &m->pos);
    return !r.err && m->dim < DIM_COUNT;
}
