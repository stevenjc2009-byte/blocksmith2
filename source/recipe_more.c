#include "recipe.h"

#include <stddef.h>

#include "block.h"
#include "item.h"
#include "item_more.h"

/* The v0.4.0 blocks' recipes (recipe.h): after the blk- group's own and
 * before the dyes, so no index counted from either end moves. */

#define SM BLOCK_SMOOTH_STONE

/* Nine of an item make a block, and the block the nine again. */
#define NINE(i, b) { 3, 3, { i, i, i, i, i, i, i, i, i }, b, 1 }, { 1, 1, { b }, i, 9 }

static const Recipe RECIPES_MORE[] = {
    { 2, 2, { SM, SM, SM, SM }, BLOCK_POLISHED_STONE, 4 }, /* BLK-6 */
    { 1, 2, { BLOCK_STONE_SLAB, BLOCK_STONE_SLAB }, BLOCK_CHISELED_STONE, 1 }, /* BLK-8 */
    { 1, 2, { BLOCK_STONE_BRICKS, BLOCK_STONE_BRICKS }, BLOCK_PILLAR, 2 },
    NINE(ITEM_IRON_INGOT, BLOCK_IRON_BLOCK), /* BLK-16 */
    NINE(ITEM_GOLD_INGOT, BLOCK_GOLD_BLOCK),
    NINE(ITEM_DIAMOND, BLOCK_DIAMOND_BLOCK),
    NINE(ITEM_LAPIS_LAZULI, BLOCK_LAPIS_BLOCK),
    NINE(ITEM_EMERALD, BLOCK_EMERALD_BLOCK),
    NINE(ITEM_COAL, BLOCK_COAL_BLOCK), /* BLK-17 */
    NINE(BLOCK_SUGAR_CANE, BLOCK_CANE_BUNDLE),
    NINE(ITEM_BONE, BLOCK_BONE_BLOCK), /* BLK-10 */
    /* BLK-25: two dirt and two gravel on the diagonal, four of the coarse kind */
    { 2, 2, { BLOCK_DIRT, BLOCK_GRAVEL, BLOCK_GRAVEL, BLOCK_DIRT }, BLOCK_COARSE_DIRT, 4 },
    /* BLK-14: moss beside cobblestone, mossy cobblestone (either way round) */
    { 2, 1, { BLOCK_COBBLESTONE, BLOCK_MOSS_BLOCK }, BLOCK_MOSSY_COBBLESTONE, 1 },
    /* BLK-13: four glass, sticks round the corners */
    { 3, 3, { ITEM_STICK, BLOCK_GLASS, ITEM_STICK, BLOCK_GLASS, BLOCK_AIR, BLOCK_GLASS, ITEM_STICK, BLOCK_GLASS, ITEM_STICK }, BLOCK_FRAMED_GLASS, 1 },
};

#undef SM

#define COUNT ((int)(sizeof RECIPES_MORE / sizeof RECIPES_MORE[0]))

int recipe_more_count(void)
{
    return COUNT + recipe_item_count() + recipe_build_count(); /* the v0.4.0 item picks' (recipe_item.c) after them, then the build picks' */
}

const Recipe *recipe_more_at(int i)
{
    if (i >= COUNT + recipe_item_count()) /* BUILD-5 and on (recipe_build.c) */
        return recipe_build_at(i - COUNT - recipe_item_count());
    if (i >= COUNT)
        return recipe_item_at(i - COUNT);
    return i >= 0 ? &RECIPES_MORE[i] : NULL;
}
