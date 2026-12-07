#include "trade.h"

#include <stddef.h>

#include "block.h"
#include "item.h"
#include "picker.h"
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

bool trade_can(const Hotbar *hb, const Bag *bag, bool creative, const TradeOffer *o)
{
    return trade_have(hb, bag, o->cost) >= (creative ? 1 : o->cost_n);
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
    if (creative)
        return give_creative(hb, bag, o->goods);
    try_hb = *hb;
    try_bag = *bag;
    take(&try_hb, &try_bag, o->cost, o->cost_n);
    n = tool_is(o->goods) ? tool_uses(o->goods) : o->goods_n;
    if (item_give_n(&try_hb, &try_bag, o->goods, n) < n)
        return TRADE_FULL;
    *hb = try_hb;
    *bag = try_bag;
    return TRADE_DONE;
}
