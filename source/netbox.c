#include <string.h>

#include "block.h"
#include "furnace.h"
#include "netbox.h"

/* mp-: netbox.h. */

void netbox_reset(NetBoxSync *s)
{
    memset(s, 0, sizeof *s);
}

static bool half_at(const NetBoxHalf *h, int x, int y, int z)
{
    return h->open && h->at[0] == x && h->at[1] == y && h->at[2] == z;
}

static void put_slot(NetSlot *s, int id, int count)
{
    s->id = (uint16_t)(id > 0 && id <= NET_ITEM_MAX && count > 0 ? id : 0);
    s->count = (uint16_t)(s->id == 0 ? 0 : count > NET_COUNT_MAX ? NET_COUNT_MAX : count);
}

static void take_slot(int *id, int *count, const NetSlot *s)
{
    bool ok = net_slot_ok(s) && s->id != 0 && s->count != 0;

    *id = ok ? s->id : BLOCK_AIR;
    *count = ok ? s->count : 0;
}

static void ask(NetBoxHalf *h, NetClient *nc, int x, int y, int z, bool oven)
{
    netclient_box_open(nc, x, y, z);
    h->open = true;
    h->have = false; /* till its slots come, nothing is sent */
    h->oven = oven;
    h->at[0] = x;
    h->at[1] = y;
    h->at[2] = z;
}

void netbox_sync(NetBoxSync *s, NetClient *nc, const Chest *ch, Boxes *bs)
{
    bool want = ch->open && !ch->table && !ch->anvil && !ch->brew, twin = want && ch->twin; /* PLAY-9, PLAY-8: an anvil's, a stand's own, as a table's */
    int i, k;

    if ((s->h[0].open && (!want || !half_at(&s->h[0], ch->x, ch->y, ch->z))) ||
        (s->h[1].open && (!twin || !half_at(&s->h[1], ch->tx, ch->ty, ch->tz)))) {
        netclient_box_close(nc); /* the server shuts both */
        s->h[0].open = s->h[1].open = false;
    }
    if (want && !s->h[0].open)
        ask(&s->h[0], nc, ch->x, ch->y, ch->z, ch->oven);
    if (twin && !s->h[1].open) /* after the first: the server puts it beside */
        ask(&s->h[1], nc, ch->tx, ch->ty, ch->tz, false);
    for (k = 0; k < NETBOX_HALVES; k++) {
        NetBoxHalf *h = &s->h[k];
        const Box *b = h->open && h->have ? box_at(bs, h->at[0], h->at[1], h->at[2]) : NULL;

        for (i = 0; b && i < NET_BOX_SLOTS; i++) {
            NetSlot now;

            put_slot(&now, b->block[i], b->count[i]);
            if (now.id != h->sent[i].id || now.count != h->sent[i].count) {
                netclient_box_slot(nc, h->at[0], h->at[1], h->at[2], i, now.id, now.count);
                h->sent[i] = now;
            }
        }
    }
}

static NetBoxHalf *find(NetBoxSync *s, const NetAt *at)
{
    int k;

    for (k = 0; k < NETBOX_HALVES; k++)
        if (half_at(&s->h[k], at->x, at->y, at->z))
            return &s->h[k];
    return NULL;
}

void netbox_take(NetBoxSync *s, const NetBox *nb, Boxes *bs)
{
    NetBoxHalf *h = find(s, &nb->at);
    Box *b;
    int i;

    if (!h || !(b = box_get(bs, nb->at.x, nb->at.y, nb->at.z)))
        return;
    for (i = 0; i < NET_BOX_SLOTS; i++) {
        take_slot(&b->block[i], &b->count[i], &nb->slot[i]);
        put_slot(&h->sent[i], b->block[i], b->count[i]);
    }
    b->burn = nb->burn;
    b->burn_max = nb->burn_max;
    b->cook = nb->cook;
    h->have = true;
}

void netbox_take_slot(NetBoxSync *s, const NetBoxSlot *m, Boxes *bs)
{
    NetBoxHalf *h = find(s, &m->at);
    Box *b;

    if (!h || !h->have || m->slot >= NET_BOX_SLOTS || !(b = box_at(bs, m->at.x, m->at.y, m->at.z)))
        return;
    take_slot(&b->block[m->slot], &b->count[m->slot], &m->item);
    put_slot(&h->sent[m->slot], b->block[m->slot], b->count[m->slot]);
}

static bool ready(const NetBoxHalf *h, int x, int y, int z)
{
    return half_at(h, x, y, z) && h->have;
}

bool netbox_waiting(const NetBoxSync *s, const Chest *ch)
{
    if (!ch->open || ch->table || ch->anvil || ch->brew)
        return false;
    return !ready(&s->h[0], ch->x, ch->y, ch->z) || (ch->twin && !ready(&s->h[1], ch->tx, ch->ty, ch->tz));
}

void netbox_step(NetBoxSync *s, Boxes *bs, float dt)
{
    int ms = (int)(dt * 1000.0f + 0.5f), k;

    for (k = 0; k < NETBOX_HALVES && ms > 0; k++) {
        NetBoxHalf *h = &s->h[k];
        Box *b = h->open && h->have && h->oven ? box_at(bs, h->at[0], h->at[1], h->at[2]) : NULL;
        Box run;

        if (!b)
            continue;
        run = *b; /* what it cooks or burns up is the server's to say */
        furnace_step(&run, ms);
        b->burn = run.burn;
        b->burn_max = run.burn_max;
        b->cook = run.cook;
    }
}
