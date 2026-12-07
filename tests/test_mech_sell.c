#include <string.h>

#include "test.h"
#include "test_mech.h"

#include "bag.h"
#include "block.h"
#include "hotbar.h"
#include "item.h"
#include "trade.h"
#include "vill.h"

/* MECH-19: the grower buys melon slices and pumpkins as it does wheat, the herder any raw
 * meat as it does chicken, each one for one; the rest of the offers are as they were. */

static Hotbar s_hb;
static Bag s_bag;

static void kit(void)
{
    int i;

    memset(&s_hb, 0, sizeof s_hb);
    bag_init(&s_bag);
    for (i = 0; i < HOTBAR_SLOTS; i++)
        s_hb.block[i] = BLOCK_AIR;
    for (i = 0; i < BAG_SLOTS; i++)
        s_bag.block[i] = BLOCK_AIR;
}

static void put(int slot, int id, int n)
{
    s_bag.block[slot] = id;
    s_bag.count[slot] = n;
}

static int have(int id)
{
    return trade_have(&s_hb, &s_bag, id);
}

static const TradeOffer *offer(int job, int k)
{
    int n;

    return &trade_offers(job, &n)[k];
}

void test_mech_sell(void)
{
    const TradeOffer *wheat = offer(VILL_GROWER, 0), *chicken = offer(VILL_HERDER, 1);

    CHECK_EQ_INT(wheat->cost == ITEM_WHEAT && wheat->goods == ITEM_EMERALD, 1);
    CHECK_EQ_INT(chicken->cost == ITEM_RAW_CHICKEN && chicken->goods == ITEM_EMERALD, 1);
    /* Melon slices alone pay for it. */
    kit();
    put(0, ITEM_MELON_SLICE, wheat->cost_n);
    CHECK_EQ_INT(trade_can(&s_hb, &s_bag, false, wheat), 1);
    CHECK_EQ_INT(trade_make(&s_hb, &s_bag, false, wheat), TRADE_DONE);
    CHECK_EQ_INT(have(ITEM_MELON_SLICE), 0);
    CHECK_EQ_INT(have(ITEM_EMERALD), 1);
    /* A pumpkin counts as one. */
    kit();
    put(0, BLOCK_PUMPKIN, wheat->cost_n);
    CHECK_EQ_INT(trade_make(&s_hb, &s_bag, false, wheat), TRADE_DONE);
    CHECK_EQ_INT(have(BLOCK_PUMPKIN), 0);
    /* Mixed: the wheat goes first, then the slices, then the pumpkins; extra stays. */
    kit();
    put(0, ITEM_MELON_SLICE, 15);
    put(1, ITEM_WHEAT, 6);
    put(2, BLOCK_PUMPKIN, 5);
    CHECK_EQ_INT(trade_make(&s_hb, &s_bag, false, wheat), TRADE_DONE);
    CHECK_EQ_INT(have(ITEM_WHEAT), 0);
    CHECK_EQ_INT(have(ITEM_MELON_SLICE), 15 - (wheat->cost_n - 6));
    CHECK_EQ_INT(have(BLOCK_PUMPKIN), 5);
    CHECK_EQ_INT(have(ITEM_EMERALD), 1);
    /* One short of the count between them: nothing taken, nothing given. */
    kit();
    put(0, ITEM_WHEAT, 7);
    put(1, ITEM_MELON_SLICE, 6);
    put(2, BLOCK_PUMPKIN, wheat->cost_n - 7 - 6 - 1);
    CHECK_EQ_INT(trade_can(&s_hb, &s_bag, false, wheat), 0);
    CHECK_EQ_INT(trade_make(&s_hb, &s_bag, false, wheat), TRADE_SHORT);
    CHECK_EQ_INT(have(ITEM_WHEAT) + have(ITEM_MELON_SLICE) + have(ITEM_EMERALD), 13);
    /* Raw meat is not a crop. */
    kit();
    put(0, ITEM_RAW_PORK, 40);
    CHECK_EQ_INT(trade_can(&s_hb, &s_bag, false, wheat), 0);
    /* The herder: any raw meat, the chicken first; crops are not meat. */
    kit();
    put(0, ITEM_RAW_PORK, 4);
    put(1, ITEM_RAW_BEEF, 4);
    put(2, ITEM_RAW_MUTTON, 2);
    put(3, ITEM_RAW_CHICKEN, chicken->cost_n - 10);
    CHECK_EQ_INT(trade_make(&s_hb, &s_bag, false, chicken), TRADE_DONE);
    CHECK_EQ_INT(have(ITEM_RAW_PORK) + have(ITEM_RAW_BEEF) + have(ITEM_RAW_MUTTON) + have(ITEM_RAW_CHICKEN), 0);
    CHECK_EQ_INT(have(ITEM_EMERALD), 1);
    kit();
    put(0, ITEM_RAW_CHICKEN, 5);
    put(1, ITEM_RAW_MUTTON, 20);
    CHECK_EQ_INT(trade_make(&s_hb, &s_bag, false, chicken), TRADE_DONE);
    CHECK_EQ_INT(have(ITEM_RAW_CHICKEN), 0); /* the chicken first */
    CHECK_EQ_INT(have(ITEM_RAW_MUTTON), 20 - (chicken->cost_n - 5));
    kit();
    put(0, ITEM_WHEAT, 40);
    CHECK_EQ_INT(trade_can(&s_hb, &s_bag, false, chicken), 0);
    /* Creative: one of any of them is held enough. */
    kit();
    put(0, BLOCK_PUMPKIN, 1);
    CHECK_EQ_INT(trade_can(&s_hb, &s_bag, true, wheat), 1);
    CHECK_EQ_INT(trade_can(&s_hb, &s_bag, true, chicken), 0);
    /* The offers that are not sales are as they were: a plain cost is only itself. */
    kit();
    put(0, ITEM_COAL, 11);
    CHECK_EQ_INT(trade_can(&s_hb, &s_bag, false, offer(VILL_FORGER, 0)), 0);
    put(0, ITEM_COAL, 12);
    CHECK_EQ_INT(trade_make(&s_hb, &s_bag, false, offer(VILL_FORGER, 0)), TRADE_DONE);
    CHECK_EQ_INT(have(ITEM_COAL), 0);
}
