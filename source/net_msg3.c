#include <string.h>

#include "net_msg.h"
#include "net_msg_in.h"
#include "dim.h" /* DIM-1: DIM_COUNT */

/* mp-: the multiplayer messages, part three (net_msg.h): v8's player hit
 * (MP-1) and waypoints (UI-1). */

bool net_put_pvp(NetW *w, unsigned slot)
{
    int s;

    if (slot >= NET_SLOTS) {
        w->err = true;
        return false;
    }
    s = net_frame_begin(w, NET_C_PVP);
    netw_u8(w, (uint8_t)slot);
    return net_frame_end(w, s);
}

bool net_get_pvp(const uint8_t *p, int n, unsigned *slot)
{
    NetR r;

    if (!net_msg_open(&r, p, n, NET_C_PVP))
        return false;
    *slot = netr_u8(&r);
    return !r.err && *slot < NET_SLOTS;
}

static bool mark_ok(const NetMark *m)
{
    return m->index < NET_MARK_MAX && m->flags <= (NET_MARK_LIVE | NET_MARK_SHARED) &&
           m->color < NET_MARK_COLORS && m->dim < DIM_COUNT && m->x > -(1 << 25) && m->x < (1 << 25) &&
           m->z > -(1 << 25) && m->z < (1 << 25);
}

bool net_put_mark(NetW *w, int type, const NetMark *m)
{
    int s;

    if ((type != NET_C_MARK && type != NET_S_MARK) || !mark_ok(m)) {
        w->err = true;
        return false;
    }
    s = net_frame_begin(w, type);
    netw_u8(w, m->index);
    netw_u8(w, m->flags);
    netw_u8(w, m->color);
    netw_u8(w, m->dim);
    netw_i32(w, m->x);
    netw_i32(w, m->z);
    netw_str(w, m->name, NET_MARK_NAME);
    if (type == NET_S_MARK)
        netw_str(w, m->owner, NET_NAME_MAX);
    return net_frame_end(w, s);
}

bool net_get_mark(const uint8_t *p, int n, int type, NetMark *m)
{
    NetR r;

    memset(m, 0, sizeof *m);
    if ((type != NET_C_MARK && type != NET_S_MARK) || !net_msg_open(&r, p, n, type))
        return false;
    m->index = (uint8_t)netr_u8(&r);
    m->flags = (uint8_t)netr_u8(&r);
    m->color = (uint8_t)netr_u8(&r);
    m->dim = (uint8_t)netr_u8(&r);
    m->x = netr_i32(&r);
    m->z = netr_i32(&r);
    netr_str(&r, m->name, NET_MARK_NAME);
    if (type == NET_S_MARK)
        netr_str(&r, m->owner, NET_NAME_MAX);
    return !r.err && mark_ok(m);
}
