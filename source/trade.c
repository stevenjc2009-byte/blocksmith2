#include "trade.h"

#include <stddef.h>

#include "block.h"
#include "item.h"
#include "picker.h"
#include "stats.h"
#include "tool.h"
#include "vill.h"

/* vil- group: the villagers' offers and making a trade (trade.h). */

static const TradeOffer k_offers[VILL_JOBS][TRADE_MAX] = {
    { /* grower */
      { ITEM_WHEAT, 20, ITEM_EMERALD, 1 },
      { ITEM_EMERALD, 1, ITEM_BREAD, 6 },
      { ITEM_EMERALD, 1, ITEM_APPLE, 4 },
      { ITEM_EMERALD, 1, ITEM_SEEDS, 12 },
      { ITEM_EMERALD, 1, ITEM_CARROT, 4 }, /* PLAY-7: where carrots and potatoes are found */
      { ITEM_EMERALD, 1, ITEM_POTATO, 4 } },
    { /* forger */
      { ITEM_COAL, 12, ITEM_EMERALD, 1 },
      { ITEM_IRON_INGOT, 4, ITEM_EMERALD, 1 },
      { ITEM_EMERALD, 2, ITEM_BUCKET, 1 },
      { ITEM_EMERALD, 6, ITEM_IRON_SWORD, 1 } },
    { /* scribe */
      { ITEM_PAPER, 20, ITEM_EMERALD, 1 },
      { ITEM_EMERALD, 1, ITEM_BOOK, 2 },
      { ITEM_EMERALD, 3, ITEM_LAPIS_LAZULI, 6 },
      { ITEM_EMERALD, 1, BLOCK_TORCH, 4 } },
    { /* herder */
      { BLOCK_WOOL_WHITE, 16, ITEM_EMERALD, 1 },
      { ITEM_RAW_CHICKEN, 12, ITEM_EMERALD, 1 },
      { ITEM_EMERALD, 1, ITEM_COOKED_BEEF, 5 },
      { ITEM_EMERALD, 1, ITEM_COOKED_PORK, 5 } },
};

/* MECH-19: what a villager takes for a cost besides the cost itself. The grower's wheat
 * is as good as a melon's slices or a pumpkin; the herder's chicken as any raw meat. One
 * for one: the offer's own count is the rate. */
static const int k_crops[] = { ITEM_WHEAT, ITEM_MELON_SLICE, BLOCK_PUMPKIN };
static const int k_meats[] = { ITEM_RAW_CHICKEN, ITEM_RAW_PORK, ITEM_RAW_BEEF, ITEM_RAW_MUTTON };

/* The ids that pay for `cost` (the first is the cost itself): all of one list, or just it. */
static int paying(int cost, const int **ids)
{
    if (cost == k_crops[0]) {
        *ids = k_crops;
        return (int)(sizeof k_crops / sizeof k_crops[0]);
    }
    if (cost == k_meats[0]) {
        *ids = k_meats;
        return (int)(sizeof k_meats / sizeof k_meats[0]);
    }
    *ids = NULL; /* just the cost itself */
    return 1;
}

const TradeOffer *trade_offers(int job, int *n)
{
    if (job < 0 || job >= VILL_JOBS) {
        *n = 0;
        return NULL;
    }
    for (*n = 0; *n < TRADE_MAX && k_offers[job][*n].goods_n > 0; ++*n)
        ; /* PLAY-7: a job's offers end at its first empty one */
    return k_offers[job];
}

int trade_have(const Hotbar *hb, const Bag *bag, int id)
{
    int s, n = 0;

    for (s = 0; s < BAG_SLOTS; s++)
        n += bag->block[s] == id ? bag->count[s] : 0;
    for (s = 0; s < HOTBAR_SLOTS; s++)
        n += hb->block[s] == id ? hb->count[s] : 0;
    return n;
}

/* How many of what pays for cost the hotbar and bag hold. */
static int held(const Hotbar *hb, const Bag *bag, int cost)
{
    const int *ids;
    int k, n = paying(cost, &ids), have = 0;

    if (n == 1)
        return trade_have(hb, bag, cost);
    for (k = 0; k < n; k++)
        have += trade_have(hb, bag, ids[k]);
    return have;
}

bool trade_can(const Hotbar *hb, const Bag *bag, bool creative, const TradeOffer *o)
{
    return held(hb, bag, o->cost) >= (creative ? 1 : o->cost_n);
}

/* Take n of id, the bag's slots first, then the hotbar's (there are enough). */
static void take(Hotbar *hb, Bag *bag, int id, int n)
{
    int s;

    for (s = 0; s < BAG_SLOTS + HOTBAR_SLOTS && n > 0; s++) {
        int *block = s < BAG_SLOTS ? &bag->block[s] : &hb->block[s - BAG_SLOTS];
        int *count = s < BAG_SLOTS ? &bag->count[s] : &hb->count[s - BAG_SLOTS];
        int k;

        if (*block != id || *count <= 0)
            continue;
        k = *count < n ? *count : n;
        *count -= k;
        n -= k;
        if (*count <= 0) {
            *block = BLOCK_AIR;
            *count = 0;
        }
    }
}

/* Take n of what pays for cost: the cost itself first, then the rest in their order. */
static void take_cost(Hotbar *hb, Bag *bag, int cost, int n)
{
    const int *ids;
    int k, m = paying(cost, &ids);

    if (m == 1) {
        take(hb, bag, cost, n);
        return;
    }
    for (k = 0; k < m && n > 0; k++) {
        int have = trade_have(hb, bag, ids[k]), use = have < n ? have : n;

        take(hb, bag, ids[k], use);
        n -= use;
    }
}

/* Creative: one slot of id into the first empty slot, unless already held. */
static int give_creative(Hotbar *hb, Bag *bag, int id)
{
    int s;

    if (trade_have(hb, bag, id) > 0)
        return TRADE_DONE;
    for (s = 0; s < HOTBAR_SLOTS; s++)
        if (hb->block[s] == BLOCK_AIR) {
            hb->block[s] = id;
            hb->count[s] = picker_stack(id);
            return TRADE_DONE;
        }
    for (s = 0; s < BAG_SLOTS; s++)
        if (bag->block[s] == BLOCK_AIR) {
            bag->block[s] = id;
            bag->count[s] = picker_stack(id);
            return TRADE_DONE;
        }
    return TRADE_FULL;
}

int trade_make(Hotbar *hb, Bag *bag, bool creative, const TradeOffer *o)
{
    Hotbar try_hb;
    Bag try_bag;
    int n;

    if (!trade_can(hb, bag, creative, o))
        return TRADE_SHORT;
    if (creative) {
        int r = give_creative(hb, bag, o->goods);

        if (r == TRADE_DONE)
            stats_bump(STATS_TRADES, 1); /* MECH-24 */
        return r;
    }
    try_hb = *hb;
    try_bag = *bag;
    take_cost(&try_hb, &try_bag, o->cost, o->cost_n);
    n = tool_is(o->goods) ? tool_uses(o->goods) : o->goods_n;
    if (item_give_n(&try_hb, &try_bag, o->goods, n) < n)
        return TRADE_FULL;
    *hb = try_hb;
    *bag = try_bag;
    stats_bump(STATS_TRADES, 1); /* MECH-24 */
    return TRADE_DONE;
}
