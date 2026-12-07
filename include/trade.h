#ifndef TRADE_H
#define TRADE_H

#include <stdbool.h>

#include "bag.h"
#include "hotbar.h"

/* vil- group (roadmap row 9-19): what villagers (vill.h) trade, and making
 * a trade from the player's hotbar and bag. Plain C, no 3DS calls, so the
 * PC tests run it; the panel is trade_ui.h.
 *
 * Each job has up to TRADE_MAX offers (PLAY-7: the grower six, the rest four), cost_n of cost for goods_n of goods:
 * some sell a job's goods for emeralds (ITEM_EMERALD), some buy what the
 * player gathers for one, so emeralds come from trading.
 *
 * In a survival world a trade takes the cost, the bag's slots first and
 * then the hotbar's (as the recipe list does, craft_list.h), and gives the
 * goods (item_give_n(); a tool goes whole with its full uses). Too few of
 * the cost (TRADE_SHORT) or no room for the goods once the cost is gone
 * (TRADE_FULL) leaves both as they were.
 * In a creative world nothing is used up and every slot holds one (as the
 * picker gives them): the cost must be held, nothing is taken, and the
 * goods go, one slot as the picker would give it (picker_stack()), into
 * the first empty slot, the hotbar's then the bag's, unless already held;
 * TRADE_FULL if there is no empty slot. */

#define TRADE_MAX 6 /* PLAY-7: was 4; the grower sells carrots and potatoes too */

typedef struct {
    int cost, cost_n;   /* what the player gives, how many */
    int goods, goods_n; /* what he gets, how many */
} TradeOffer;

enum { TRADE_DONE, TRADE_SHORT, TRADE_FULL };

/* Job's offers (VILL_*); *n how many (0 for no job). */
const TradeOffer *trade_offers(int job, int *n);

/* MECH-19: wheat is paid for as well by melon slices or pumpkins, and raw chicken by raw
 * pork, beef or mutton: trade_can() and trade_make() count and take what pays for an
 * offer's cost, the cost itself first, one for one (the panel still draws the cost). */

/* How many of id the hotbar and bag hold, between them. */
int trade_have(const Hotbar *hb, const Bag *bag, int id);

/* Do they hold enough for o (survival: cost_n of its cost; creative: one)? */
bool trade_can(const Hotbar *hb, const Bag *bag, bool creative, const TradeOffer *o);

/* Make o once (see above). Returns TRADE_DONE, TRADE_SHORT or TRADE_FULL. */
int trade_make(Hotbar *hb, Bag *bag, bool creative, const TradeOffer *o);

#endif
