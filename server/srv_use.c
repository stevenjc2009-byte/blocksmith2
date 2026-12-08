#include "srv.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "block.h"
#include "box.h"
#include "chest_pair.h"
#include "hotbar.h"
#include "loot.h"
#include "shape_world.h"
#include "sign.h"
#include "use.h"
#include "world_coords.h"

/* mp-: what a player does to the world (srv.h): block edits, chests and
 * furnaces, hits, drops and signs. The server checks each one (in reach,
 * not too many, a real block) and does it to its own world; a refused
 * edit sends the player the cell as it really is. */

bool srv_box_block(int block)
{
    return block_is_chest(block) || block_is_furnace(block) || block == BLOCK_BARREL || /* mp-: a barrel too */
           block == BLOCK_HOPPER || block == BLOCK_DROPPER; /* BUILD-6 */
}

/* Is the middle of cell (x, y, z) within SRV_REACH of c's eyes? */
static bool reach(const SrvConn *c, float x, float y, float z, float more)
{
    float dx = x - c->x, dy = y - (c->y + 1.6f), dz = z - c->z;

    return dx * dx + dy * dy + dz * dz <= (SRV_REACH + more) * (SRV_REACH + more);
}

static bool cell_reach(const SrvConn *c, int x, int y, int z)
{
    return reach(c, (float)x + 0.5f, (float)y + 0.5f, (float)z + 0.5f, 0.0f);
}

static void edit_one(Server *s, SrvConn *c, const NetCell *e)
{
    SrvDim *d = srv_dim(s, c);
    World *w = &d->world;
    int x = e->x, y = e->y, z = e->z, old, old_state;
    bool loaded = world_chunk(w, block_to_chunk(x), block_to_chunk(z)) != NULL;

    if (y < 1 || y >= 128 || !block_id_ok(e->block) || !loaded || c->dead || c->tokens < 1.0f ||
        !cell_reach(c, x, y, z) || (e->block == BLOCK_RIFT && !srv_rift_ok(d, x, y, z)) || /* und-: lit frames only */
        !srv_claim_may(s, c, x, z)) { /* MP-5: another's land */
        c->refused++;
        s->edits_refused++;
        if (loaded && y >= 0 && y < 128) /* put its cell back as it is */
            srv_send_cell(c, x, y, z, world_get(w, x, y, z), world_shape_state(w, x, y, z));
        return;
    }
    c->tokens -= 1.0f;
    old = world_get(w, x, y, z);
    old_state = world_shape_state(w, x, y, z);
    if (old == e->block && old_state == e->state)
        return;
    s->dirty_from = (int)(c - s->conn);
    if (old != e->block) {
        if (block_is_sign(old))
            sign_broke(&w->signs, x, y, z, old);
        loot_broke(&w->boxes, w->seed, x, y, z, old, old_state); /* WORLD-4: a made chest's treasure first */
        if (srv_box_block(old)) /* what it held drops (survival); its Box goes */
            use_chest_broke(&d->drops, &w->boxes, &s->cfg.rules, x, y, z, old);
        if (e->block == BLOCK_AIR) /* hunt: a chest's or barrel's self too, as single play's (use_mined()) */
            use_broke_cell(&d->drops, &s->cfg.rules, s->cfg.seed, x, y, z, old, old_state,
                           world_get(w, x, y + 1, z), c->st.held);
    }
    world_set_shape(w, x, y, z, e->block, e->state);
    srv_record(d, x, y, z, world_get(w, x, y, z), world_shape_state(w, x, y, z));
    s->dirty_from = -1;
    s->edits_total++;
}

void srv_edit(Server *s, SrvConn *c, const NetCell *cells, int n)
{
    int i;

    for (i = 0; i < n; i++)
        edit_one(s, c, &cells[i]);
}

static bool box_reach(Server *s, SrvConn *c, const NetAt *at)
{
    return cell_reach(c, at->x, at->y, at->z) && srv_box_block(world_get(&srv_dim(s, c)->world, at->x, at->y, at->z)) &&
           srv_claim_may(s, c, at->x, at->z); /* MP-5 */
}

/* mp-: open the box at at: the other half of the double chest open
 * already goes beside it (c->box[1]), anything else shuts what was open. */
static void box_open(Server *s, SrvConn *c, const NetAt *at)
{
    SrvBox *sb = &c->box[0];
    World *w = &srv_dim(s, c)->world;
    int twin[3];
    Box *b;

    if (!box_reach(s, c, at))
        return;
    if (s->cfg.rules.mode == GAMEMODE_SURVIVAL) /* WORLD-4: a made chest is filled as it first opens */
        loot_take(w, at->x, at->y, at->z);
    if (!(b = box_get(&w->boxes, at->x, at->y, at->z)))
        return;
    if (sb->open && block_is_chest(world_get(w, sb->x, sb->y, sb->z)) &&
        chest_partner(w, sb->x, sb->y, sb->z, twin) && twin[0] == at->x && twin[1] == at->y &&
        twin[2] == at->z)
        sb = &c->box[1];
    else
        c->box[1].open = false;
    sb->open = true;
    sb->x = at->x;
    sb->y = at->y;
    sb->z = at->z;
    srv_send_box(sb, c, b);
    sb->sent_at = s->now;
}

static void box_slot(Server *s, SrvConn *c, const NetBoxSlot *m)
{
    SrvBox *sb = NULL;
    Box *b;
    int i;

    for (i = 0; i < SRV_BOXES; i++)
        if (c->box[i].open && m->at.x == c->box[i].x && m->at.y == c->box[i].y && m->at.z == c->box[i].z)
            sb = &c->box[i];
    if (!sb || m->slot >= BOX_SLOTS || !box_reach(s, c, &m->at) ||
        !(b = box_at(&srv_dim(s, c)->world.boxes, sb->x, sb->y, sb->z)))
        return;
    b->block[m->slot] = m->item.count ? m->item.id : BLOCK_AIR;
    b->count[m->slot] = m->item.id ? m->item.count : 0;
    sb->sent.slot[m->slot] = m->item; /* it has it: no echo */
}

static void hit(Server *s, SrvConn *c, unsigned i)
{
    Creature *cr;
    Hotbar hb;
    float dx, dz, len;

    if (i >= CREATURE_MAX || c->dead || c->tokens < 1.0f)
        return;
    cr = &srv_dim(s, c)->cs.c[i];
    if (!cr->live || !reach(c, cr->x, cr->y + 0.5f, cr->z, 1.0f))
        return;
    c->tokens -= 1.0f;
    memset(&hb, 0, sizeof hb);
    hb.block[0] = c->st.held;
    hb.count[0] = 1;
    dx = cr->x - c->x;
    dz = cr->z - c->z;
    len = sqrtf(dx * dx + dz * dz);
    if (len > 0.001f) {
        dx /= len;
        dz /= len;
    }
    use_hit(&srv_dim(s, c)->drops, &srv_dim(s, c)->cs, &hb, &s->cfg.rules, (int)i, dx, dz);
}

static void drop(Server *s, SrvConn *c, const NetDrop *m)
{
    float x = net_unfix(m->pos.x), y = net_unfix(m->pos.y), z = net_unfix(m->pos.z);

    /* hunt: dead or not, as the spill on RESPAWN (game_net_spill()) goes
     * while the player's last state still says dead */
    if (m->count == 0 || m->item == 0 || c->tokens < 1.0f || !reach(c, x, y, z, 0.0f))
        return;
    c->tokens -= 1.0f;
    dropped_pop(&srv_dim(s, c)->drops, x, y, z, m->item, m->count);
}

/* The words on sign (x, y, z), to everyone whose square holds it but c. */
void srv_sign_out(Server *s, SrvConn *c, int x, int y, int z)
{
    Sign *sg = sign_at(&srv_dim(s, c)->world.signs, x, y, z);
    char text[SIGN_TEXT_SIZE];
    NetSign m;
    int cx = block_to_chunk(x), cz = block_to_chunk(z), i;

    memset(&m, 0, sizeof m);
    m.at.x = x;
    m.at.y = (uint8_t)y;
    m.at.z = z;
    if (sg)
        sign_text(sg, text);
    else /* mp-: rubbed out: blank, so the others' goes too (it was not sent) */
        text[0] = 0;
    snprintf(m.text, sizeof m.text, "%s", text);
    for (i = 0; i < NET_SLOTS; i++) {
        SrvConn *o = s->player[i];
        NetW w;

        if (!o || o == c || o->dim != c->dim || !o->sub || cx < o->scx - s->cfg.view || cx > o->scx + s->cfg.view ||
            cz < o->scz - s->cfg.view || cz > o->scz + s->cfg.view)
            continue;
        if (srv_send_begin(o, &w)) {
            net_put_sign(&w, NET_S_SIGN, &m);
            srv_send_end(o, &w);
        }
    }
}

static void sign(Server *s, SrvConn *c, const NetSign *m)
{
    if (c->dead || c->tokens < 1.0f || !cell_reach(c, m->at.x, m->at.y, m->at.z) ||
        !block_is_sign(world_get(&srv_dim(s, c)->world, m->at.x, m->at.y, m->at.z)) ||
        !srv_claim_may(s, c, m->at.x, m->at.z)) /* MP-5 */
        return;
    c->tokens -= 1.0f;
    if (sign_write(&srv_dim(s, c)->world.signs, m->at.x, m->at.y, m->at.z, m->text))
        srv_sign_out(s, c, m->at.x, m->at.y, m->at.z);
}

bool srv_use(Server *s, SrvConn *c, const uint8_t *p, int n)
{
    union {
        NetAt at;
        NetBoxSlot slot;
        NetDrop drop;
        NetSign sign;
        NetSlot inv[NET_INV_SLOTS];
    } u;
    unsigned i;

    switch (p[0]) {
    case NET_C_BOX_OPEN:
        if (!net_get_at(p, n, NET_C_BOX_OPEN, &u.at))
            return false;
        box_open(s, c, &u.at);
        return true;
    case NET_C_BOX_SLOT:
        if (!net_get_box_slot(p, n, NET_C_BOX_SLOT, &u.slot))
            return false;
        box_slot(s, c, &u.slot);
        return true;
    case NET_C_BOX_CLOSE:
        if (n != 1)
            return false;
        c->box[0].open = c->box[1].open = false;
        return true;
    case NET_C_HIT:
        if (!net_get_hit(p, n, &i))
            return false;
        hit(s, c, i);
        return true;
    case NET_C_INV:
        if (!net_get_inv(p, n, u.inv))
            return false;
        memcpy(c->inv, u.inv, sizeof c->inv); /* the client's word (docs/multiplayer.md) */
        return true;
    case NET_C_DROP:
        if (!net_get_drop(p, n, &u.drop))
            return false;
        drop(s, c, &u.drop);
        return true;
    case NET_C_SIGN:
        if (!net_get_sign(p, n, NET_C_SIGN, &u.sign))
            return false;
        sign(s, c, &u.sign);
        return true;
    }
    return srv_mob(s, c, p, n); /* mp-: USE, TRADE */
}
