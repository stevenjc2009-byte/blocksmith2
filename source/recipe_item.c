#include "item_more.h"

#include <stddef.h>

#include "block.h"

/* The v0.4.0 item picks' recipes (item_more.h), chained in by
 * recipe_more.c: after the blocks' own, before the dyes', so no index
 * counted from the end moves. */

#define GN ITEM_GOLD_NUGGET

static const Recipe RECIPES_ITEM[] = {
    { 1, 1, { ITEM_GOLD_INGOT }, ITEM_GOLD_NUGGET, 9 }, /* ITM-23: the iron nugget's twin */
    { 3, 3, { GN, GN, GN, GN, ITEM_APPLE, GN, GN, GN, GN }, ITEM_GOLDEN_APPLE, 1 }, /* ITM-7 */
    { 3, 1, { ITEM_WHEAT, ITEM_COCOA_BEANS, ITEM_WHEAT }, ITEM_COOKIE, 8 }, /* ITM-9: pumpkin pie is not built, there is no sugar */
    { 3, 3, { GN, GN, GN, GN, GN, GN, GN, GN, GN }, ITEM_GOLD_INGOT, 1 },
    { 3, 3, { BLOCK_AIR, ITEM_GOLD_INGOT, BLOCK_AIR, ITEM_GOLD_INGOT, ITEM_IRON_INGOT, ITEM_GOLD_INGOT, BLOCK_AIR, ITEM_GOLD_INGOT, BLOCK_AIR }, ITEM_CLOCK, 1 }, /* ITM-3: gold round iron (no redstone here) */
};

#undef GN

#define COUNT ((int)(sizeof RECIPES_ITEM / sizeof RECIPES_ITEM[0]))

int recipe_item_count(void)
{
    return COUNT;
}

const Recipe *recipe_item_at(int i)
{
    return i >= 0 && i < COUNT ? &RECIPES_ITEM[i] : NULL;
}
