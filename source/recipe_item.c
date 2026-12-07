#include "item_more.h"

#include <stddef.h>

#include "block.h"
#include "tool_more.h"

/* The v0.4.0 item picks' recipes (item_more.h), chained in by
 * recipe_more.c: after the blocks' own, before the dyes', so no index
 * counted from the end moves. */

#define GN ITEM_GOLD_NUGGET
#define ST ITEM_STICK
#define NO BLOCK_AIR
#define FE ITEM_IRON_INGOT
#define GO ITEM_GOLD_INGOT
#define DI ITEM_DIAMOND

static const Recipe RECIPES_ITEM[] = {
    { 1, 1, { ITEM_GOLD_INGOT }, ITEM_GOLD_NUGGET, 9 }, /* ITM-23: the iron nugget's twin */
    { 3, 3, { GN, GN, GN, GN, ITEM_APPLE, GN, GN, GN, GN }, ITEM_GOLDEN_APPLE, 1 }, /* ITM-7 */
    { 3, 1, { ITEM_WHEAT, ITEM_COCOA_BEANS, ITEM_WHEAT }, ITEM_COOKIE, 8 }, /* ITM-9: pumpkin pie is not built, there is no sugar */
    { 3, 3, { GN, GN, GN, GN, GN, GN, GN, GN, GN }, ITEM_GOLD_INGOT, 1 },
    { 3, 3, { BLOCK_AIR, ITEM_GOLD_INGOT, BLOCK_AIR, ITEM_GOLD_INGOT, ITEM_IRON_INGOT, ITEM_GOLD_INGOT, BLOCK_AIR, ITEM_GOLD_INGOT, BLOCK_AIR }, ITEM_CLOCK, 1 }, /* ITM-3: gold round iron (no redstone here) */
    { 1, 3, { GO, BLOCK_GLASS, GO }, ITEM_ZOOM_LENS, 1 }, /* ITM-14: a glass block between two gold ingots */
    { 3, 2, { BLOCK_GLASS, NO, BLOCK_GLASS, NO, BLOCK_GLASS, NO }, ITEM_GLASS_BOTTLE, 3 }, /* ITM-20: a V of glass, as the bucket's */
    /* ITM-13: the axes, shovels and hoes, laid as the stone ones are (recipe.c) with an ingot or a gem; a tool's count is its uses */
    { 2, 3, { FE, FE, FE, ST, NO, ST }, ITEM_IRON_AXE, TOOL_IRON_USES },
    { 2, 3, { GO, GO, GO, ST, NO, ST }, ITEM_GOLD_AXE, TOOL_GOLD_USES },
    { 2, 3, { DI, DI, DI, ST, NO, ST }, ITEM_DIAMOND_AXE, TOOL_DIAMOND_UNITS },
    { 1, 3, { FE, ST, ST }, ITEM_IRON_SHOVEL, TOOL_IRON_USES },
    { 1, 3, { GO, ST, ST }, ITEM_GOLD_SHOVEL, TOOL_GOLD_USES },
    { 1, 3, { DI, ST, ST }, ITEM_DIAMOND_SHOVEL, TOOL_DIAMOND_UNITS },
    { 2, 3, { FE, FE, NO, ST, NO, ST }, ITEM_IRON_HOE, TOOL_IRON_USES },
    { 2, 3, { GO, GO, NO, ST, NO, ST }, ITEM_GOLD_HOE, TOOL_GOLD_USES },
    { 2, 3, { DI, DI, NO, ST, NO, ST }, ITEM_DIAMOND_HOE, TOOL_DIAMOND_UNITS },
};

#undef GN
#undef ST
#undef NO
#undef FE
#undef GO
#undef DI

#define COUNT ((int)(sizeof RECIPES_ITEM / sizeof RECIPES_ITEM[0]))

int recipe_item_count(void)
{
    return COUNT;
}

const Recipe *recipe_item_at(int i)
{
    return i >= 0 && i < COUNT ? &RECIPES_ITEM[i] : NULL;
}
