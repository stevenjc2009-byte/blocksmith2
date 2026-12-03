#include "netclient.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "netname.h"

/* mp-: the multiplayer client core, the sending side (netclient.h). */

void netclient_init(NetClient *nc, const uint8_t id[NET_ID_BYTES], const char *name,
                    const uint8_t outfit[NET_OUTFIT])
{
    memset(nc, 0, sizeof *nc);
    nc->phase = NETC_IDLE;
    nc->hello.magic = NET_MAGIC;
    nc->hello.version = NET_VERSION;
    memcpy(nc->hello.id, id, NET_ID_BYTES);
    netname_clean(name, nc->hello.name);
    memcpy(nc->hello.outfit, outfit, NET_OUTFIT);
    netrx_init(&nc->rx);
}

void netclient_free(NetClient *nc)
{
    int i;

    for (i = 0; i < NETC_CHUNKS; i++) {
        free(nc->chunks[i].e);
        nc->chunks[i].e = NULL;
        nc->chunks[i].used = false;
    }
    nc->chunk_count = 0;
}

/* A writer over the free end of the out buffer; done() keeps what it wrote. */
static void out_begin(NetClient *nc, NetW *w)
{
    netw_init(w, nc->out + nc->out_n, NETC_OUT_CAP - nc->out_n);
}

static void out_done(NetClient *nc, const NetW *w)
{
    if (w->err)
        nc->broken = true; /* the server is not reading: give up */
    else
        nc->out_n += w->n;
}

void netclient_start(NetClient *nc)
{
    NetW w;

    if (nc->phase != NETC_IDLE)
        return;
    out_begin(nc, &w);
    net_put_hello(&w, &nc->hello);
    out_done(nc, &w);
    nc->phase = NETC_JOINING;
}

bool netclient_feed(NetClient *nc, const uint8_t *data, int n)
{
    while (n > 0 && !nc->broken) {
        int k = netrx_push(&nc->rx, data, n), len;
        const uint8_t *p;

        data += k;
        n -= k;
        nc->bytes_in += (unsigned long)k;
        while ((len = netrx_frame(&nc->rx, &p)) > 0) {
            nc->msgs_in++;
            if (!netclient_handle(nc, p, len)) {
                nc->broken = true;
                break;
            }
            netrx_pop(&nc->rx);
        }
        if (len < 0 || (k == 0 && n > 0))
            nc->broken = true;
    }
    return !nc->broken;
}

int netclient_out(NetClient *nc, const uint8_t **data)
{
    *data = nc->out;
    return nc->out_n;
}

void netclient_sent(NetClient *nc, int k)
{
    if (k <= 0)
        return;
    if (k > nc->out_n)
        k = nc->out_n;
    memmove(nc->out, nc->out + k, (size_t)(nc->out_n - k));
    nc->out_n -= k;
    nc->bytes_out += (unsigned long)k;
}

static void flush_edits(NetClient *nc)
{
    NetW w;

    if (nc->edits_n == 0 || nc->phase != NETC_PLAYING)
        return;
    out_begin(nc, &w);
    net_put_edit(&w, nc->edits, nc->edits_n);
    out_done(nc, &w);
    nc->edits_n = 0;
}

static bool same_state(const NetState *a, const NetState *b)
{
    return a->pos.x == b->pos.x && a->pos.y == b->pos.y && a->pos.z == b->pos.z && a->yaw == b->yaw &&
           a->pitch == b->pitch && a->flags == b->flags && a->hits == b->hits && a->held == b->held &&
           a->health == b->health;
}

/* The inventory, if it changed since the last one sent. */
static void flush_inv(NetClient *nc)
{
    NetW w;

    if (!nc->inv_new || nc->phase != NETC_PLAYING)
        return;
    out_begin(nc, &w);
    net_put_inv(&w, nc->inv);
    out_done(nc, &w);
    memcpy(nc->inv_sent, nc->inv, sizeof nc->inv);
    nc->inv_new = false;
    nc->inv_clock = 0.0f;
}

void netclient_tick(NetClient *nc, float dt)
{
    NetW w;

    if (dt > 0.0f && dt < 10.0f)
        nc->now += dt;
    if (nc->phase != NETC_PLAYING)
        return;
    nc->state_clock += dt;
    nc->inv_clock += dt;
    flush_edits(nc);
    if (nc->state_new && nc->state_clock >= NETC_SEND_EVERY &&
        (!nc->state_ever || !same_state(&nc->state, &nc->state_sent))) {
        nc->state.seq = (uint16_t)(nc->state_sent.seq + 1);
        out_begin(nc, &w);
        net_put_state(&w, &nc->state);
        out_done(nc, &w);
        nc->state_sent = nc->state;
        nc->state_ever = true;
        nc->state_clock = 0.0f;
        nc->state.flags &= (uint8_t)~NET_F_RESPAWN; /* once */
    }
    if (nc->inv_clock >= NETC_INV_EVERY)
        flush_inv(nc);
}

void netclient_set_state(NetClient *nc, const NetState *s)
{
    uint8_t respawn = nc->state.flags & NET_F_RESPAWN;

    nc->state = *s;
    nc->state.flags |= respawn; /* kept until it is sent */
    nc->state_new = true;
}

void netclient_edit(NetClient *nc, int x, int y, int z, int block, int state)
{
    NetCell *c;

    if (y < 0 || y > 255)
        return;
    if (nc->edits_n == NET_EDIT_UP_MAX)
        flush_edits(nc);
    if (nc->edits_n == NET_EDIT_UP_MAX)
        return; /* not playing yet */
    c = &nc->edits[nc->edits_n++];
    c->x = x;
    c->y = (uint8_t)y;
    c->z = z;
    c->block = (uint8_t)block;
    c->state = (uint8_t)state;
}

void netclient_chat(NetClient *nc, const char *text)
{
    NetChat m;
    NetW w;

    if (nc->phase != NETC_PLAYING)
        return;
    m.from = NET_FROM_SERVER;
    netname_chat(text, m.text);
    if (m.text[0] == '\0')
        return;
    out_begin(nc, &w);
    net_put_chat(&w, NET_C_CHAT, &m);
    out_done(nc, &w);
}

static void set_at(NetAt *a, int x, int y, int z)
{
    a->x = x;
    a->y = (uint8_t)(y < 0 ? 0 : y > 255 ? 255 : y);
    a->z = z;
}

void netclient_box_open(NetClient *nc, int x, int y, int z)
{
    NetAt a;
    NetW w;

    if (nc->phase != NETC_PLAYING)
        return;
    flush_edits(nc); /* a chest just placed is there first */
    set_at(&a, x, y, z);
    out_begin(nc, &w);
    net_put_at(&w, NET_C_BOX_OPEN, &a);
    out_done(nc, &w);
}

void netclient_box_slot(NetClient *nc, int x, int y, int z, int slot, int id, int count)
{
    NetBoxSlot m;
    NetW w;

    if (nc->phase != NETC_PLAYING || slot < 0 || slot >= NET_BOX_SLOTS)
        return;
    set_at(&m.at, x, y, z);
    m.slot = (uint8_t)slot;
    m.item.id = (uint16_t)(id < 0 ? 0 : id);
    m.item.count = (uint16_t)(count < 0 ? 0 : count);
    flush_inv(nc); /* bugs-4: the bag first, or an item moved into the chest is in both */
    out_begin(nc, &w);
    net_put_box_slot(&w, NET_C_BOX_SLOT, &m);
    out_done(nc, &w);
}

void netclient_box_close(NetClient *nc)
{
    NetW w;

    nc->box_open = false;
    if (nc->phase != NETC_PLAYING)
        return;
    flush_inv(nc);
    out_begin(nc, &w);
    net_put_simple(&w, NET_C_BOX_CLOSE);
    out_done(nc, &w);
}

void netclient_hit(NetClient *nc, int creature)
{
    NetW w;

    if (nc->phase != NETC_PLAYING || creature < 0 || creature > 65535)
        return;
    out_begin(nc, &w);
    net_put_hit(&w, (unsigned)creature);
    out_done(nc, &w);
}

static void mob(NetClient *nc, int type, int creature, int held, int offer)
{
    NetMob m;
    NetW w;

    if (nc->phase != NETC_PLAYING || creature < 0 || creature > 65535 || held < 0 || held > NET_ITEM_MAX ||
        offer < 0 || offer > 15)
        return;
    memset(&m, 0, sizeof m);
    m.creature = (uint16_t)creature;
    m.held = (uint16_t)held;
    m.offer = (uint8_t)offer;
    out_begin(nc, &w);
    net_put_mob(&w, type, &m);
    out_done(nc, &w);
}

void netclient_use(NetClient *nc, int creature, int held)
{
    mob(nc, NET_C_USE, creature, held, 0);
}

void netclient_trade(NetClient *nc, int creature, int offer)
{
    mob(nc, NET_C_TRADE, creature, 0, offer);
}

void netclient_set_inv(NetClient *nc, const NetSlot inv[NET_INV_SLOTS])
{
    if (memcmp(inv, nc->inv_sent, sizeof nc->inv) == 0 && !nc->inv_new)
        return;
    memcpy(nc->inv, inv, sizeof nc->inv);
    nc->inv_new = true;
}

void netclient_drop(NetClient *nc, int item, int count, float x, float y, float z)
{
    NetDrop m;
    NetW w;

    if (nc->phase != NETC_PLAYING || item < 1 || count < 1 || count > 255)
        return;
    m.item = (uint16_t)item;
    m.count = (uint8_t)count;
    m.pos.x = net_fix(x);
    m.pos.y = net_fix(y);
    m.pos.z = net_fix(z);
    out_begin(nc, &w);
    net_put_drop(&w, &m);
    out_done(nc, &w);
}

void netclient_sign(NetClient *nc, int x, int y, int z, const char *text)
{
    NetSign m;
    NetW w;

    if (nc->phase != NETC_PLAYING)
        return;
    flush_edits(nc); /* the sign itself first */
    set_at(&m.at, x, y, z);
    strncpy(m.text, text, NET_SIGN_MAX);
    m.text[NET_SIGN_MAX] = '\0';
    out_begin(nc, &w);
    net_put_sign(&w, NET_C_SIGN, &m);
    out_done(nc, &w);
}

void netclient_bye(NetClient *nc)
{
    NetW w;

    if (nc->phase == NETC_PLAYING) {
        flush_edits(nc);
        flush_inv(nc); /* bugs-4: the bag as it was left */
        out_begin(nc, &w);
        net_put_simple(&w, NET_C_BYE);
        out_done(nc, &w);
    }
    nc->phase = NETC_CLOSED;
}

void netclient_lerp_to(NetLerp *l, float now, float x, float y, float z, float yaw, bool snap)
{
    NetPose here;

    if (snap) {
        l->from[0] = l->to[0] = x;
        l->from[1] = l->to[1] = y;
        l->from[2] = l->to[2] = z;
        l->yaw_from = l->yaw_to = yaw;
        l->dur = NETC_LERP;
        l->t0 = now - NETC_LERP;
        l->at = now;
        return;
    }
    /* glide over the real gap since the last update, so a thing sent 5
     * times a second keeps moving until the next one comes */
    netclient_lerp_at(l, now, &here); /* from where it is drawn now: no jump */
    l->dur = now - l->at;
    if (!(l->dur > NETC_LERP))
        l->dur = NETC_LERP;
    if (l->dur > NETC_LERP_MAX)
        l->dur = NETC_LERP_MAX;
    l->at = now;
    l->from[0] = here.x;
    l->from[1] = here.y;
    l->from[2] = here.z;
    l->yaw_from = here.yaw;
    l->to[0] = x;
    l->to[1] = y;
    l->to[2] = z;
    l->yaw_to = yaw;
    l->t0 = now;
}

void netclient_lerp_at(const NetLerp *l, float now, NetPose *out)
{
    float k = (now - l->t0) / (l->dur > 0.0f ? l->dur : NETC_LERP), d;

    if (!(k > 0.0f))
        k = 0.0f;
    if (k > 1.0f)
        k = 1.0f;
    out->x = l->from[0] + (l->to[0] - l->from[0]) * k;
    out->y = l->from[1] + (l->to[1] - l->from[1]) * k;
    out->z = l->from[2] + (l->to[2] - l->from[2]) * k;
    d = l->yaw_to - l->yaw_from; /* the short way round */
    d -= 6.2831853f * floorf((d + 3.1415927f) / 6.2831853f);
    out->yaw = l->yaw_from + d * k;
    out->pitch = 0.0f;
}
