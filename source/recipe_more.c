#include "recipe.h"

#include <stddef.h>

#include "block.h"
#include "item.h"

/* The v0.4.0 blocks' recipes (recipe.h): after the blk- group's own and
 * before the dyes, so no index counted from either end moves. */

#define SM BLOCK_SMOOTH_STONE

static const Recipe RECIPES_MORE[] = {
    { 2, 2, { SM, SM, SM, SM }, BLOCK_POLISHED_STONE, 4 }, /* BLK-6 */
    { 1, 2, { BLOCK_STONE_SLAB, BLOCK_STONE_SLAB }, BLOCK_CHISELED_STONE, 1 }, /* BLK-8 */
    { 1, 2, { BLOCK_STONE_BRICKS, BLOCK_STONE_BRICKS }, BLOCK_PILLAR, 2 },
};

#undef SM

#define COUNT ((int)(sizeof RECIPES_MORE / sizeof RECIPES_MORE[0]))

int recipe_more_count(void)
{
    return COUNT;
}

const Recipe *recipe_more_at(int i)
{
    return i >= 0 && i < COUNT ? &RECIPES_MORE[i] : NULL;
}
