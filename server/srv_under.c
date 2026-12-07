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

#define UNDER_MAGIC 0x44325342u /* "BS2D": before DIM-1, a 52-byte link */
#define DIM_MAGIC 0x45325342u   /* "BS2E": DIM-1, the link as a blob (its length first) */

/* DIM-1: each dimension but home has its folder (dim.h's row), as under/. */
static void dim_path(char *path, size_t n, const Server *s, int k, const char *name)
{
    snprintf(path, n, "%s/%s/%s", s->cfg.dir, dim_info(k)->folder, name);
}

bool srv_dims_init(Server *s)
{
    char path[260];
    int k, j;

    for (k = 1; k < DIM_COUNT; k++) {
        snprintf(path, sizeof path, "%s/%s", s->cfg.dir, dim_info(k)->folder);
        if (!srv_mkdir(path))
            return false;
    }
    for (k = 0; k < DIM_COUNT; k++) {
        SrvDim *d = &s->dim[k];

        d->s = s;
        d->dim = k;
        if (k == DIM_HOME)
            snprintf(path, sizeof path, "%s/regions", s->cfg.dir);
        else
            dim_path(path, sizeof path, s, k, "regions");
        if (!srv_edits_init(&d->edits, path)) {
            for (j = 0; j < k; j++)
                srv_edits_free(&s->dim[j].edits);
            return false;
        }
    }
    for (k = 0; k < DIM_COUNT; k++) {
        creatures_init(&s->dim[k].cs);
        world_init(&s->dim[k].world, s->cfg.seed);
        s->dim[k].world.dim = k; /* not under_switch(): the sky light's switch is the game's */
    }
    s->link.dim = DIM_HOME;
    return true;
}

void srv_dims_free(Server *s)
{
    int k;

    for (k = 0; k < DIM_COUNT; k++) {
        world_release(&s->dim[k].world);
        srv_edits_free(&s->dim[k].edits);
    }
}

SrvDim *srv_dim(Server *s, const SrvConn *c)
{
    return &s->dim[dim_ok(c->dim) ? c->dim : DIM_HOME];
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

/* Dimension k's world.dat: the link (read back from the underworld's
 * only), its chests, signs and creatures, and who was in it. */
static bool dim_write(Server *s, int k)
{
    SrvDim *d = &s->dim[k];
    size_t nb = save_boxes_size(&d->world.boxes), ns = save_signs_size(&d->world.signs),
           nc = save_creatures_size(&d->cs);
    long cap = 68 + UNDER_DAT_SIZE + (long)(nb + ns + nc) + (long)s->seen_n * NET_ID_BYTES;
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
    netw_u32(&w, DIM_MAGIC);
    under_link_pack(&s->link, link);
    blob(&w, link, UNDER_DAT_SIZE);
    blob(&w, tmp, save_boxes_pack(&d->world.boxes, tmp));
    blob(&w, tmp, save_signs_pack(&d->world.signs, tmp));
    blob(&w, tmp, save_creatures_pack(&d->cs, tmp));
    for (i = 0; i < s->seen_n; i++)
        below += s->seen[i].dim == k;
    netw_u32(&w, below);
    for (i = 0; i < s->seen_n; i++)
        if (s->seen[i].dim == k)
            netw_bytes(&w, s->seen[i].id, NET_ID_BYTES);
    netw_u32(&w, save_crc32(buf, (size_t)w.n));
    dim_path(path, sizeof path, s, k, "world.dat");
    ok = !w.err && srv_write_file(path, buf, w.n);
    free(buf);
    free(tmp);
    return ok;
}

bool srv_under_write(Server *s)
{
    int k;
    bool ok = true;

    for (k = 1; k < DIM_COUNT; k++)
        ok = dim_write(s, k) && ok;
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

/* Dimension k's world.dat (under/world.dat for the underworld) into s
 * (after srv_world_read(): the players are known). Before DIM-1 ("BS2D")
 * its link was 52 bytes. False only if it is there and damaged. */
static bool dim_read(Server *s, int k)
{
    SrvDim *d = &s->dim[k];
    char path[260];
    long n, bn, sn, cn, ln = 0;
    uint8_t *data, link[UNDER_DAT_V1_SIZE];
    const uint8_t *bp, *sp, *cp, *lp = NULL;
    uint32_t below, i, magic;
    NetR r;

    dim_path(path, sizeof path, s, k, "world.dat");
    data = srv_read_file(path, &n);
    if (!data)
        return true; /* never saved: no one has been below */
    netr_init(&r, data, n >= 4 ? (int)(n - 4) : 0);
    if (n < 8 || save_crc32(data, (size_t)(n - 4)) !=
                     (uint32_t)(data[n - 4] | data[n - 3] << 8 | data[n - 2] << 16 | (uint32_t)data[n - 1] << 24) ||
        ((magic = netr_u32(&r)) != DIM_MAGIC && magic != UNDER_MAGIC)) {
        free(data);
        fprintf(stderr, "bs2server: %s is damaged\n", path);
        return false;
    }
    if (magic == UNDER_MAGIC) {
        netr_bytes(&r, link, UNDER_DAT_V1_SIZE);
        lp = link;
        ln = UNDER_DAT_V1_SIZE;
    } else {
        lp = get_blob(&r, &ln);
    }
    if (!r.err && lp && k == DIM_UNDER) /* the link: the underworld's file's */
        under_link_unpack(lp, ln, &s->link);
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
            p->dim = (uint8_t)k;
    }
    free(data);
    return true;
}

bool srv_dims_open(Server *s)
{
    int k;

    for (k = 1; k < DIM_COUNT; k++)
        if (!dim_read(s, k))
            return false;
    for (k = 0; k < DIM_COUNT; k++) {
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
    srv_log(s, "%s went %s", c->name, dim == DIM_UNDER ? "below" : dim == DIM_HOME ? "above" : dim_info(dim)->name);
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
        to = &s->dim[under_gate_to(&from->world, &g)]; /* DIM-2: the keystone's */
        under_arrive_link(&to->world, &s->link, c->dim, &g, pos);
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
    if (c->dead && c->dim != DIM_HOME && m.dim == DIM_HOME) { /* dead below: up, to respawn */
        float pos[3];

        pos[0] = (float)s->spawn_x + 0.5f;
        pos[1] = (float)srv_spawn_y(s, s->spawn_x, s->spawn_z);
        pos[2] = (float)s->spawn_z + 0.5f;
        cross(s, c, DIM_HOME, pos);
    }
    return true;
}
