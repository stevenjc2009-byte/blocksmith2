#include "net_msg.h"
#include "net_msg_in.h"

#include <math.h>
#include <string.h>

/* mp-: the multiplayer messages, part one: frames, numbers, the join and
 * the small ones (net_msg.h). net_msg2.c has the rest. */

int net_frame_begin(NetW *w, int type)
{
    int start = w->n;

    netw_u16(w, 0); /* the length, written by net_frame_end() */
    netw_u8(w, (unsigned)type);
    return start;
}

bool net_frame_end(NetW *w, int start)
{
    int len = w->n - start - 2;

    if (w->err || start < 0 || len < 1 || len > NET_FRAME_MAX) {
        w->err = true;
        return false;
    }
    w->p[start] = (uint8_t)len;
    w->p[start + 1] = (uint8_t)(len >> 8);
    return true;
}

int32_t net_fix(float v)
{
    float f = v * NET_POS_ONE;

    if (!(f > -2.0e9f)) /* NaN too */
        return f > 0.0f ? INT32_MAX : INT32_MIN + 1;
    if (f > 2.0e9f)
        return INT32_MAX;
    return (int32_t)lroundf(f);
}

float net_unfix(int32_t v)
{
    return (float)v / NET_POS_ONE;
}

uint8_t net_yaw(float radians)
{
    float t = radians / 6.2831853f;

    if (!(t == t) || t > 1.0e6f || t < -1.0e6f)
        return 0;
    t -= floorf(t);
    return (uint8_t)((int)lroundf(t * 256.0f) & 255);
}

float net_unyaw(uint8_t v)
{
    return (float)v * (6.2831853f / 256.0f);
}

int8_t net_pitch(float radians)
{
    float t = radians / 1.5707963f * 127.0f;

    if (!(t == t))
        return 0;
    if (t > 127.0f)
        t = 127.0f;
    if (t < -127.0f)
        t = -127.0f;
    return (int8_t)lroundf(t);
}

float net_unpitch(int8_t v)
{
    return (float)v * (1.5707963f / 127.0f);
}

bool net_slot_ok(const NetSlot *s)
{
    return s->id <= NET_ITEM_MAX && s->count <= NET_COUNT_MAX && (s->id != 0 || s->count == 0);
}

/* Start reading payload p (n bytes) of a message of type. */
static bool open_msg(NetR *r, const uint8_t *p, int n, int type)
{
    netr_init(r, p, n);
    return (int)netr_u8(r) == type && !r->err;
}

bool net_put_simple(NetW *w, int type)
{
    return net_frame_end(w, net_frame_begin(w, type));
}

bool net_put_u32(NetW *w, int type, uint32_t v)
{
    int s = net_frame_begin(w, type);

    netw_u32(w, v);
    return net_frame_end(w, s);
}

bool net_get_u32(const uint8_t *p, int n, int type, uint32_t *v)
{
    NetR r;

    if (!open_msg(&r, p, n, type))
        return false;
    *v = netr_u32(&r);
    return !r.err;
}

bool net_put_ping(NetW *w, uint32_t token, unsigned rtt_ms)
{
    int s = net_frame_begin(w, NET_S_PING);

    netw_u32(w, token);
    netw_u16(w, rtt_ms > 65535 ? 65535 : rtt_ms);
    return net_frame_end(w, s);
}

bool net_get_ping(const uint8_t *p, int n, uint32_t *token, unsigned *rtt_ms)
{
    NetR r;

    if (!open_msg(&r, p, n, NET_S_PING))
        return false;
    *token = netr_u32(&r);
    *rtt_ms = netr_u16(&r);
    return !r.err;
}

bool net_put_text(NetW *w, int type, const char *text, int max)
{
    int s = net_frame_begin(w, type);

    netw_str(w, text, max);
    return net_frame_end(w, s);
}

bool net_get_text(const uint8_t *p, int n, int type, char *text, int max)
{
    NetR r;

    text[0] = '\0';
    if (!open_msg(&r, p, n, type))
        return false;
    return netr_str(&r, text, max) && !r.err;
}

static void put_pos(NetW *w, const NetPos *p)
{
    netw_i32(w, p->x);
    netw_i32(w, p->y);
    netw_i32(w, p->z);
}

/* A position, its height inside -1 .. 1024 blocks (well past the world's
 * 128) and its x and z inside +-2^25 blocks: anything else is wrong. */
static bool get_pos(NetR *r, NetPos *p)
{
    const int32_t far = 1 << 30; /* 2^25 blocks */

    p->x = netr_i32(r);
    p->y = netr_i32(r);
    p->z = netr_i32(r);
    if (r->err || p->y < -NET_POS_ONE || p->y > 1024 * NET_POS_ONE || p->x > far || p->x < -far ||
        p->z > far || p->z < -far)
        r->err = true;
    return !r->err;
}

static bool get_slot(NetR *r, NetSlot *s)
{
    s->id = (uint16_t)netr_u16(r);
    s->count = (uint16_t)netr_u16(r);
    if (!r->err && !net_slot_ok(s))
        r->err = true;
    return !r->err;
}

bool net_put_hello(NetW *w, const NetHello *m)
{
    int s = net_frame_begin(w, NET_C_HELLO);

    netw_u32(w, m->magic);
    netw_u16(w, m->version);
    netw_bytes(w, m->id, NET_ID_BYTES);
    netw_str(w, m->name, NET_NAME_MAX);
    netw_bytes(w, m->outfit, NET_OUTFIT);
    return net_frame_end(w, s);
}

bool net_get_hello(const uint8_t *p, int n, NetHello *m)
{
    NetR r;

    memset(m, 0, sizeof *m);
    if (!open_msg(&r, p, n, NET_C_HELLO))
        return false;
    m->magic = netr_u32(&r);
    m->version = (uint16_t)netr_u16(&r);
    netr_bytes(&r, m->id, NET_ID_BYTES);
    netr_str(&r, m->name, NET_NAME_MAX);
    netr_bytes(&r, m->outfit, NET_OUTFIT);
    return !r.err;
}

bool net_put_state(NetW *w, const NetState *m)
{
    int s = net_frame_begin(w, NET_C_STATE);

    netw_u16(w, m->seq);
    put_pos(w, &m->pos);
    netw_u8(w, m->yaw);
    netw_u8(w, (uint8_t)m->pitch);
    netw_u8(w, m->flags);
    netw_u8(w, m->hits);
    netw_u16(w, m->held);
    netw_u8(w, m->health);
    return net_frame_end(w, s);
}

bool net_get_state(const uint8_t *p, int n, NetState *m)
{
    NetR r;

    memset(m, 0, sizeof *m);
    if (!open_msg(&r, p, n, NET_C_STATE))
        return false;
    m->seq = (uint16_t)netr_u16(&r);
    get_pos(&r, &m->pos);
    m->yaw = (uint8_t)netr_u8(&r);
    m->pitch = (int8_t)netr_i8(&r);
    m->flags = (uint8_t)netr_u8(&r);
    m->hits = (uint8_t)netr_u8(&r);
    m->held = (uint16_t)netr_u16(&r);
    m->health = (uint8_t)netr_u8(&r);
    if (!r.err && (m->held > NET_ITEM_MAX || m->pitch < -127))
        r.err = true;
    return !r.err;
}

bool net_put_edit(NetW *w, const NetCell *cells, int count)
{
    int s = net_frame_begin(w, NET_C_EDIT), i;

    if (count < 1 || count > NET_EDIT_UP_MAX) {
        w->err = true;
        return false;
    }
    netw_u8(w, (unsigned)count);
    for (i = 0; i < count; i++) {
        netw_i32(w, cells[i].x);
        netw_u8(w, cells[i].y);
        netw_i32(w, cells[i].z);
        netw_u8(w, cells[i].block);
        netw_u8(w, cells[i].state);
    }
    return net_frame_end(w, s);
}

bool net_get_edit(const uint8_t *p, int n, NetCell cells[NET_EDIT_UP_MAX], int *count)
{
    NetR r;
    int i, k;

    *count = 0;
    if (!open_msg(&r, p, n, NET_C_EDIT))
        return false;
    k = (int)netr_u8(&r);
    if (r.err || k < 1 || k > NET_EDIT_UP_MAX)
        return false;
    for (i = 0; i < k; i++) {
        cells[i].x = netr_i32(&r);
        cells[i].y = (uint8_t)netr_u8(&r);
        cells[i].z = netr_i32(&r);
        cells[i].block = (uint8_t)netr_u8(&r);
        cells[i].state = (uint8_t)netr_u8(&r);
    }
    if (r.err)
        return false;
    *count = k;
    return true;
}

bool net_put_chat(NetW *w, int type, const NetChat *m)
{
    int s = net_frame_begin(w, type);

    if (type != NET_C_CHAT && type != NET_S_CHAT) {
        w->err = true;
        return false;
    }
    if (type == NET_S_CHAT)
        netw_u8(w, m->from);
    netw_str(w, m->text, NET_CHAT_MAX);
    return net_frame_end(w, s);
}

bool net_get_chat(const uint8_t *p, int n, int type, NetChat *m)
{
    NetR r;

    memset(m, 0, sizeof *m);
    if ((type != NET_C_CHAT && type != NET_S_CHAT) || !open_msg(&r, p, n, type))
        return false;
    m->from = type == NET_S_CHAT ? (uint8_t)netr_u8(&r) : NET_FROM_SERVER;
    netr_str(&r, m->text, NET_CHAT_MAX);
    if (!r.err && m->from != NET_FROM_SERVER && m->from >= NET_SLOTS)
        r.err = true;
    return !r.err;
}

bool net_put_welcome(NetW *w, const NetWelcome *m)
{
    int s = net_frame_begin(w, NET_S_WELCOME), i;

    netw_u8(w, m->slot);
    netw_str(w, m->name, NET_NAME_MAX);
    netw_u32(w, m->seed);
    netw_u8(w, m->mode);
    netw_u8(w, m->death);
    netw_u8(w, m->view);
    netw_u32(w, m->daytime);
    netw_u8(w, m->raining);
    netw_u8(w, m->strength);
    put_pos(w, &m->pos);
    netw_u8(w, m->yaw);
    netw_u32(w, m->gen_crc);
    netw_u8(w, m->has_inv ? 1 : 0);
    for (i = 0; m->has_inv && i < NET_INV_SLOTS; i++) {
        netw_u16(w, m->inv[i].id);
        netw_u16(w, m->inv[i].count);
    }
    netw_str(w, m->motd, NET_MOTD_MAX);
    return net_frame_end(w, s);
}

bool net_get_welcome(const uint8_t *p, int n, NetWelcome *m)
{
    NetR r;
    int i;

    memset(m, 0, sizeof *m);
    if (!open_msg(&r, p, n, NET_S_WELCOME))
        return false;
    m->slot = (uint8_t)netr_u8(&r);
    netr_str(&r, m->name, NET_NAME_MAX);
    m->seed = netr_u32(&r);
    m->mode = (uint8_t)netr_u8(&r);
    m->death = (uint8_t)netr_u8(&r);
    m->view = (uint8_t)netr_u8(&r);
    m->daytime = netr_u32(&r);
    m->raining = (uint8_t)netr_u8(&r);
    m->strength = (uint8_t)netr_u8(&r);
    get_pos(&r, &m->pos);
    m->yaw = (uint8_t)netr_u8(&r);
    m->gen_crc = netr_u32(&r);
    m->has_inv = (uint8_t)netr_u8(&r);
    if (!r.err && m->has_inv > 1)
        r.err = true;
    for (i = 0; m->has_inv && i < NET_INV_SLOTS && !r.err; i++)
        get_slot(&r, &m->inv[i]);
    netr_str(&r, m->motd, NET_MOTD_MAX);
    if (!r.err && (m->slot >= NET_SLOTS || m->mode > 1 || m->view < 1 || m->view > 16 || m->raining > 1))
        r.err = true;
    return !r.err;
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
    if (!open_msg(&r, p, n, NET_S_REJECT))
        return false;
    m->code = (uint8_t)netr_u8(&r);
    netr_str(&r, m->reason, NET_REASON_MAX);
    return !r.err;
}

/* For net_msg2.c. */
void net_msg_put_pos(NetW *w, const NetPos *p) { put_pos(w, p); }
bool net_msg_get_pos(NetR *r, NetPos *p) { return get_pos(r, p); }
bool net_msg_get_slot(NetR *r, NetSlot *s) { return get_slot(r, s); }
bool net_msg_open(NetR *r, const uint8_t *p, int n, int type) { return open_msg(r, p, n, type); }
