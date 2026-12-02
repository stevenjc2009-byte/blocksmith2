#include "net_list.h"

#include <string.h>

#include "block.h"
#include "net_msg_in.h"

/* mp-: the server's list messages (net_list.h). */

int net_list_begin(NetW *w, int type, uint16_t tick)
{
    int s = net_frame_begin(w, type);

    netw_u16(w, tick);
    netw_u8(w, 0); /* the count, written by net_list_end() */
    return s;
}

bool net_list_room(const NetW *w, int start, int more)
{
    return !w->err && w->n - start - 2 + more <= NET_FRAME_MAX && w->n + more <= w->cap;
}

static bool short_step(const int16_t d[3])
{
    int i;

    for (i = 0; i < 3; i++)
        if (d[i] < -128 || d[i] > 127)
            return false;
    return true;
}

static void put_step(NetW *w, const int16_t d[3], bool step)
{
    int i;

    for (i = 0; i < 3; i++) {
        if (step)
            netw_u8(w, (uint8_t)(int8_t)d[i]);
        else
            netw_i16(w, d[i]);
    }
}

void net_list_player(NetW *w, const NetPEntry *e)
{
    /* und-: a walk's step is mostly a few 32nds, as a creature's */
    bool step = (e->mask & NET_P_POS) && !(e->mask & (NET_P_ABS | NET_P_GONE)) && short_step(e->d);

    netw_u8(w, step ? e->slot | NET_P_STEP : e->slot);
    netw_u8(w, e->mask);
    if (e->mask & NET_P_GONE)
        return;
    if (e->mask & NET_P_POS)
        put_step(w, e->d, step);
    if (e->mask & NET_P_ABS)
        net_msg_put_pos(w, &e->abs);
    if (e->mask & NET_P_LOOK) {
        netw_u8(w, e->yaw);
        netw_u8(w, (uint8_t)e->pitch);
    }
    if (e->mask & NET_P_FLAGS)
        netw_u8(w, e->flags);
    if (e->mask & NET_P_HITS)
        netw_u8(w, e->hits);
    if (e->mask & NET_P_HELD)
        netw_u16(w, e->held);
    if (e->mask & NET_P_HEALTH)
        netw_u8(w, e->health);
}

void net_list_thing(NetW *w, const NetTEntry *e)
{
    bool step = (e->mask & NET_T_POS) && short_step(e->d); /* mp-: a creature's step is mostly a few 32nds */

    netw_u16(w, e->id);
    netw_u8(w, step ? (e->mask & ~NET_T_POS) | NET_T_STEP : e->mask);
    if (e->mask & NET_T_GONE)
        return;
    if (e->mask & NET_T_NEW) {
        netw_u16(w, e->kind);
        netw_u8(w, e->count);
        net_msg_put_pos(w, &e->abs);
    }
    if (e->mask & NET_T_POS)
        put_step(w, e->d, step);
    if (e->mask & NET_T_YAW)
        netw_u8(w, e->yaw);
    if (e->mask & NET_T_FLAGS)
        netw_u8(w, e->flags);
}

bool net_list_end(NetW *w, int start, int count)
{
    if (count < 1 || count > 255 || w->err) {
        w->err = true;
        return false;
    }
    w->p[start + 5] = (uint8_t)count; /* after the length, the type and the tick */
    return net_frame_end(w, start);
}

bool net_get_players(const uint8_t *p, int n, NetPlayers *m)
{
    NetR r;
    int i, k;

    m->n = 0;
    if (!net_msg_open(&r, p, n, NET_S_PLAYERS))
        return false;
    m->tick = (uint16_t)netr_u16(&r);
    k = (int)netr_u8(&r);
    if (r.err || k > NET_SLOTS)
        return false;
    for (i = 0; i < k; i++) {
        NetPEntry *e = &m->e[i];
        bool step;
        int j;

        memset(e, 0, sizeof *e);
        e->slot = (uint8_t)netr_u8(&r);
        step = (e->slot & NET_P_STEP) != 0;
        e->slot &= (uint8_t)~NET_P_STEP;
        e->mask = (uint8_t)netr_u8(&r);
        if (r.err || e->slot >= NET_SLOTS ||
            ((e->mask & NET_P_GONE) && e->mask != NET_P_GONE) ||
            ((e->mask & NET_P_POS) && (e->mask & NET_P_ABS)) || (step && !(e->mask & NET_P_POS)))
            return false;
        if (e->mask & NET_P_POS)
            for (j = 0; j < 3; j++) /* und-: a short step is signed */
                e->d[j] = (int16_t)(step ? netr_i8(&r) : netr_i16(&r));
        if (e->mask & NET_P_ABS)
            net_msg_get_pos(&r, &e->abs);
        if (e->mask & NET_P_LOOK) {
            e->yaw = (uint8_t)netr_u8(&r);
            e->pitch = (int8_t)netr_i8(&r);
        }
        if (e->mask & NET_P_FLAGS)
            e->flags = (uint8_t)netr_u8(&r);
        if (e->mask & NET_P_HITS)
            e->hits = (uint8_t)netr_u8(&r);
        if (e->mask & NET_P_HELD)
            e->held = (uint16_t)netr_u16(&r);
        if (e->mask & NET_P_HEALTH)
            e->health = (uint8_t)netr_u8(&r);
        if (r.err || e->held > NET_ITEM_MAX)
            return false;
    }
    m->n = k;
    return true;
}

bool net_get_things(const uint8_t *p, int n, int type, NetThings *m)
{
    NetR r;
    int i, k;

    m->n = 0;
    if ((type != NET_S_CREATURES && type != NET_S_DROPS) || !net_msg_open(&r, p, n, type))
        return false;
    m->tick = (uint16_t)netr_u16(&r);
    k = (int)netr_u8(&r);
    if (r.err || k > NET_THING_MAX)
        return false;
    for (i = 0; i < k; i++) {
        NetTEntry *e = &m->e[i];

        memset(e, 0, sizeof *e);
        e->id = (uint16_t)netr_u16(&r);
        e->mask = (uint8_t)netr_u8(&r);
        if (r.err || e->id > NET_T_ID_MAX || ((e->mask & NET_T_GONE) && e->mask != NET_T_GONE) ||
            (e->mask & (NET_T_POS | NET_T_STEP)) == (NET_T_POS | NET_T_STEP))
            return false;
        if (e->mask & NET_T_NEW) {
            e->kind = (uint16_t)netr_u16(&r);
            e->count = (uint8_t)netr_u8(&r);
            net_msg_get_pos(&r, &e->abs);
        }
        if (e->mask & NET_T_STEP) {
            e->mask = (uint8_t)((e->mask & ~NET_T_STEP) | NET_T_POS);
            e->d[0] = (int16_t)netr_i8(&r);
            e->d[1] = (int16_t)netr_i8(&r);
            e->d[2] = (int16_t)netr_i8(&r);
        } else if (e->mask & NET_T_POS) {
            e->d[0] = (int16_t)netr_i16(&r);
            e->d[1] = (int16_t)netr_i16(&r);
            e->d[2] = (int16_t)netr_i16(&r);
        }
        if (e->mask & NET_T_YAW)
            e->yaw = (uint8_t)netr_u8(&r);
        if (e->mask & NET_T_FLAGS)
            e->flags = (uint8_t)netr_u8(&r);
        if (r.err || e->kind > NET_ITEM_MAX)
            return false;
    }
    m->n = k;
    return true;
}

int net_edits_begin(NetW *w, int32_t cx, int32_t cz, int flags)
{
    int s = net_frame_begin(w, NET_S_EDITS);

    netw_i32(w, cx);
    netw_i32(w, cz);
    netw_u8(w, (unsigned)flags);
    netw_u16(w, 0); /* the count, written by net_edits_end() */
    return s;
}

void net_edits_add(NetW *w, const NetCellEdit *e)
{
    netw_u16(w, e->cell);
    netw_u8(w, e->block);
    netw_u8(w, e->state);
}

bool net_edits_end(NetW *w, int start, int count)
{
    if (count < 0 || count > NET_EDIT_DOWN_MAX || w->err) {
        w->err = true;
        return false;
    }
    w->p[start + 12] = (uint8_t)count; /* length 2, type 1, cx 4, cz 4, flags 1 */
    w->p[start + 13] = (uint8_t)(count >> 8);
    return net_frame_end(w, start);
}

bool net_get_edits(const uint8_t *p, int n, NetEdits *m)
{
    NetR r;
    int i, k;

    m->n = 0;
    if (!net_msg_open(&r, p, n, NET_S_EDITS))
        return false;
    m->cx = netr_i32(&r);
    m->cz = netr_i32(&r);
    m->flags = (uint8_t)netr_u8(&r);
    k = (int)netr_u16(&r);
    if (r.err || k > NET_EDIT_DOWN_MAX || m->flags > NET_E_CLEAR)
        return false;
    for (i = 0; i < k; i++) {
        m->e[i].cell = (uint16_t)netr_u16(&r);
        m->e[i].block = (uint8_t)netr_u8(&r);
        m->e[i].state = (uint8_t)netr_u8(&r);
        if (r.err || m->e[i].cell >= NET_CELLS || !block_id_ok(m->e[i].block))
            return false; /* an unknown block would be looked up past the tables */
    }
    m->n = k;
    return true;
}

int net_cell(int lx, int y, int lz)
{
    return (lx & 15) | ((lz & 15) << 4) | ((y & 127) << 8);
}

void net_uncell(int cell, int *lx, int *y, int *lz)
{
    *lx = cell & 15;
    *lz = (cell >> 4) & 15;
    *y = (cell >> 8) & 127;
}
