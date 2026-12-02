#include "srv.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "net_buf.h"
#include "save.h"
#include "save_boxes.h"
#include "save_creatures.h"
#include "save_signs.h"
#include "under.h"

/* und-: the server's two worlds (srv.h). The one above keeps its files as
 * before (world.dat, regions/); the one below has its own folder, under/:
 * its edits in under/regions and the rest in under/world.dat (the pair of
 * rifts joined, its chests, signs and creatures, and who was below when
 * it was saved). The time and the weather are the world above's. */

#define UNDER_MAGIC 0x44325342u /* "BS2D" */

bool srv_dims_init(Server *s)
{
    char path[260];
    int k;

    snprintf(path, sizeof path, "%s/under", s->cfg.dir);
    if (!srv_mkdir(path))
        return false;
    for (k = 0; k < 2; k++) {
        SrvDim *d = &s->dim[k];

        d->s = s;
        d->dim = k;
        snprintf(path, sizeof path, k == UNDER_OVER ? "%s/regions" : "%s/under/regions", s->cfg.dir);
        if (!srv_edits_init(&d->edits, path)) {
            srv_edits_free(&s->dim[0].edits);
            return false;
        }
    }
    for (k = 0; k < 2; k++) {
        creatures_init(&s->dim[k].cs);
        world_init(&s->dim[k].world, s->cfg.seed);
        s->dim[k].world.dim = k; /* not under_switch(): the sky light's switch is the game's */
    }
    s->link.dim = UNDER_OVER;
    return true;
}

void srv_dims_free(Server *s)
{
    int k;

    for (k = 0; k < 2; k++) {
        world_release(&s->dim[k].world);
        srv_edits_free(&s->dim[k].edits);
    }
}

SrvDim *srv_dim(Server *s, const SrvConn *c)
{
    return &s->dim[c->dim == UNDER_BELOW ? UNDER_BELOW : UNDER_OVER];
}

bool srv_in(const SrvConn *c, const SrvDim *d)
{
    return c != NULL && c->dim == d->dim;
}

bool srv_rift_ok(SrvDim *d, int x, int y, int z)
{
    UnderGate g;

    return under_gate_find(&d->world, x, y, z, &g); /* in the doorway of a whole frame: lit */
}

void srv_keep(Server *s, const SrvConn *c)
{
    SrvSeen *p = srv_seen(s, c->hello.id, true);

    if (!p)
        return;
    snprintf(p->name, sizeof p->name, "%s", c->name);
    p->x = c->x;
    p->y = c->y;
    p->z = c->z;
    p->yaw = c->st.yaw;
    p->dim = (uint8_t)c->dim;
    memcpy(p->inv, c->inv, sizeof p->inv);
}

static void blob(NetW *w, const uint8_t *p, size_t n)
{
    netw_u32(w, (uint32_t)n);
    netw_bytes(w, p, (int)n);
}

bool srv_under_write(Server *s)
{
    SrvDim *d = &s->dim[UNDER_BELOW];
    size_t nb = save_boxes_size(&d->world.boxes), ns = save_signs_size(&d->world.signs),
           nc = save_creatures_size(&d->cs);
    long cap = 64 + UNDER_DAT_SIZE + (long)(nb + ns + nc) + (long)s->seen_n * NET_ID_BYTES;
    uint8_t *buf = malloc((size_t)cap), *tmp = malloc(nb + ns + nc + 1), link[UNDER_DAT_SIZE];
    char path[260];
    uint32_t below = 0;
    NetW w;
    int i;
    bool ok;

    if (!buf || !tmp) {
        free(buf);
        free(tmp);
        return false;
    }
    netw_init(&w, buf, (int)cap);
    netw_u32(&w, UNDER_MAGIC);
    under_link_pack(&s->link, link);
    netw_bytes(&w, link, UNDER_DAT_SIZE);
    blob(&w, tmp, save_boxes_pack(&d->world.boxes, tmp));
    blob(&w, tmp, save_signs_pack(&d->world.signs, tmp));
    blob(&w, tmp, save_creatures_pack(&d->cs, tmp));
    for (i = 0; i < s->seen_n; i++)
        below += s->seen[i].dim == UNDER_BELOW;
    netw_u32(&w, below);
    for (i = 0; i < s->seen_n; i++)
        if (s->seen[i].dim == UNDER_BELOW)
            netw_bytes(&w, s->seen[i].id, NET_ID_BYTES);
    netw_u32(&w, save_crc32(buf, (size_t)w.n));
    snprintf(path, sizeof path, "%s/under/world.dat", s->cfg.dir);
    ok = !w.err && srv_write_file(path, buf, w.n);
    free(buf);
    free(tmp);
    return ok;
}

static const uint8_t *get_blob(NetR *r, long *n)
{
    uint32_t len = netr_u32(r);
    const uint8_t *p = r->p + r->pos;

    if (r->err || len > (uint32_t)(r->n - r->pos)) {
        r->err = true;
        *n = 0;
        return NULL;
    }
    r->pos += (int)len;
    *n = (long)len;
    return p;
}

/* under/world.dat into s (after srv_world_read(): the players are known).
 * False only if it is there and damaged. */
static bool under_read(Server *s)
{
    SrvDim *d = &s->dim[UNDER_BELOW];
    char path[260];
    long n, bn, sn, cn;
    uint8_t *data, link[UNDER_DAT_SIZE];
    const uint8_t *bp, *sp, *cp;
    uint32_t below, i;
    NetR r;

    snprintf(path, sizeof path, "%s/under/world.dat", s->cfg.dir);
    data = srv_read_file(path, &n);
    if (!data)
        return true; /* never saved: no one has been below */
    netr_init(&r, data, n >= 4 ? (int)(n - 4) : 0);
    if (n < 8 || save_crc32(data, (size_t)(n - 4)) !=
                     (uint32_t)(data[n - 4] | data[n - 3] << 8 | data[n - 2] << 16 | (uint32_t)data[n - 1] << 24) ||
        netr_u32(&r) != UNDER_MAGIC) {
        free(data);
        fprintf(stderr, "bs2server: %s is damaged\n", path);
        return false;
    }
    netr_bytes(&r, link, UNDER_DAT_SIZE);
    if (!r.err)
        under_link_unpack(link, UNDER_DAT_SIZE, &s->link);
    bp = get_blob(&r, &bn);
    sp = get_blob(&r, &sn);
    cp = get_blob(&r, &cn);
    if (bp && save_boxes_ok(bp, bn))
        save_boxes_unpack(bp, bn, &d->world.boxes);
    if (sp && save_signs_ok(sp, sn))
        save_signs_unpack(sp, sn, &d->world.signs);
    if (cp && save_creatures_ok(cp, cn))
        save_creatures_unpack(cp, cn, &d->cs);
    below = netr_u32(&r);
    for (i = 0; i < below && !r.err; i++) {
        uint8_t id[NET_ID_BYTES];
        SrvSeen *p;

        netr_bytes(&r, id, NET_ID_BYTES);
        if (!r.err && (p = srv_seen(s, id, false)) != NULL)
            p->dim = UNDER_BELOW;
    }
    free(data);
    return true;
}

bool srv_dims_open(Server *s)
{
    int k;

    if (!under_read(s))
        return false;
    for (k = 0; k < 2; k++) {
        SrvDim *d = &s->dim[k];

        d->world.seed = s->cfg.seed;
        water_flow_init(&d->flow);
        srv_sim_attach(d);
        dropped_init(&d->drops);
    }
    return true;
}

static void say_dim(SrvConn *c)
{
    NetDim m;
    NetW w;

    m.dim = (uint8_t)c->dim;
    m.pos.x = net_fix(c->x);
    m.pos.y = net_fix(c->y);
    m.pos.z = net_fix(c->z);
    if (srv_send_begin(c, &w)) {
        net_put_dim(&w, NET_S_DIM, &m);
        srv_send_end(c, &w);
    }
}

/* c into world dim, feet at pos: all it was told of the world it left is
 * forgotten (the client drops it on S_DIM), and the new one's square sent. */
static void cross(Server *s, SrvConn *c, int dim, const float pos[3])
{
    int i;

    c->dim = dim;
    c->x = pos[0];
    c->y = pos[1];
    c->z = pos[2];
    c->st.pos.x = net_fix(c->x);
    c->st.pos.y = net_fix(c->y);
    c->st.pos.z = net_fix(c->z);
    c->st_at = s->now;
    c->tele = true; /* its moves count once one comes from the far rift */
    c->tele_x = c->x;
    c->tele_y = c->y;
    c->tele_z = c->z;
    c->tele_at = s->now;
    c->crossing = true;
    c->rift.t = 0.0f;
    c->rift.armed = false; /* it stands in the far rift: out first */
    for (i = 0; i < NET_SLOTS; i++)
        c->sp[i].seen = false;
    for (i = 0; i < CREATURE_MAX; i++)
        c->sc[i].seen = false;
    for (i = 0; i < DROPPED_MAX; i++)
        c->sd[i].seen = false;
    for (i = 0; i < SRV_BOXES; i++)
        c->box[i].open = false;
    c->trading = 0;
    c->foe = 0;
    c->sub = false;
    say_dim(c);
    srv_sim_load(&s->dim[dim]);
    srv_send_square(s, c);
    srv_log(s, "%s went %s", c->name, dim == UNDER_BELOW ? "below" : "above");
}

void srv_under_step(Server *s, float dt)
{
    int i;

    for (i = 0; i < NET_SLOTS; i++) {
        SrvConn *c = s->player[i];
        SrvDim *from, *to;
        UnderGate g;
        float pos[3];

        if (!c || c->crossing)
            continue;
        from = srv_dim(s, c);
        if (!under_timer_step(&c->rift, !c->dead && under_in_rift(&from->world, c->x, c->y, c->z), dt) ||
            !under_gate_at(&from->world, c->x, c->y, c->z, &g))
            continue;
        to = &s->dim[c->dim == UNDER_BELOW ? UNDER_OVER : UNDER_BELOW];
        under_arrive_link(&to->world, &s->link, &g, pos);
        cross(s, c, to->dim, pos);
    }
}

bool srv_under_msg(Server *s, SrvConn *c, const uint8_t *p, int n)
{
    NetDim m;

    if (!net_get_dim(p, n, NET_C_DIM, &m))
        return false;
    if (c->crossing) {
        if (m.dim == c->dim)
            c->crossing = false; /* it has the new world: what it says now is for it */
        return true;
    }
    if (c->dead && c->dim == UNDER_BELOW && m.dim == UNDER_OVER) { /* dead below: up, to respawn */
        float pos[3];

        pos[0] = (float)s->spawn_x + 0.5f;
        pos[1] = (float)srv_spawn_y(s, s->spawn_x, s->spawn_z);
        pos[2] = (float)s->spawn_z + 0.5f;
        cross(s, c, UNDER_OVER, pos);
    }
    return true;
}
