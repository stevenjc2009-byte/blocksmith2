#include "recipe.h"

#include <stddef.h>

#include "block.h"
#include "item.h"

/* The blk- group's recipes (blk.h), after recipe.c's own, the upgrades
 * included, so no older index moves. dye-: the dyes and the coloured wool
 * (recipe_dye.c) come between its own and the itm- group's, so an index
 * counted from either end stays put. */

#define PL RECIPE_ANY_PLANKS
#define ST ITEM_STICK
#define S BLOCK_STONE
#define SS BLOCK_SANDSTONE
#define WH ITEM_WHEAT
#define IC BLOCK_ICE
#define NU ITEM_IRON_NUGGET /* itm- */

static const Recipe RECIPES_BLK[] = {
    /* Each log saws into four of its own planks (the oak log's is recipe.c's). */
    { 1, 1, { BLOCK_BIRCH_LOG }, BLOCK_BIRCH_PLANKS, 4 },
    { 1, 1, { BLOCK_SPRUCE_LOG }, BLOCK_SPRUCE_PLANKS, 4 },
    { 1, 1, { BLOCK_DARK_OAK_LOG }, BLOCK_DARK_OAK_PLANKS, 4 },
    { 1, 1, { BLOCK_JUNGLE_LOG }, BLOCK_JUNGLE_PLANKS, 4 },
    { 1, 1, { BLOCK_ACACIA_LOG }, BLOCK_ACACIA_PLANKS, 4 },
    /* A row of books between planks above and below (itm-: Minecraft's). */
    { 3, 3, { PL, PL, PL, ITEM_BOOK, ITEM_BOOK, ITEM_BOOK, PL, PL, PL }, BLOCK_BOOKSHELF, 1 },
    { 2, 2, { S, S, S, S }, BLOCK_STONE_BRICKS, 4 },
    { 2, 1, { BLOCK_STONE_BRICKS, BLOCK_MOSSY_COBBLESTONE }, BLOCK_MOSSY_STONE_BRICKS, 1 },
    { 2, 2, { SS, SS, SS, SS }, BLOCK_CUT_SANDSTONE, 4 },
    { 1, 2, { SS, SS }, BLOCK_CHISELED_SANDSTONE, 1 },
    { 3, 3, { WH, WH, WH, WH, WH, WH, WH, WH, WH }, BLOCK_HAY_BALE, 1 },
    { 1, 1, { BLOCK_HAY_BALE }, ITEM_WHEAT, 9 },
    { 3, 3, { IC, IC, IC, IC, IC, IC, IC, IC, IC }, BLOCK_PACKED_ICE, 1 },
    { 1, 1, { BLOCK_PUMPKIN }, BLOCK_CARVED_PUMPKIN, 1 },
    { 1, 2, { BLOCK_CARVED_PUMPKIN, BLOCK_TORCH }, BLOCK_JACK_O_LANTERN, 1 },
    { 3, 3, { NU, NU, NU, NU, BLOCK_TORCH, NU, NU, NU, NU }, BLOCK_LANTERN, 1 }, /* itm-: in nuggets */
};

static const Recipe RECIPES_ITM[] = {
    /* itm- group, Minecraft's: three cane in a row, three paper; three
     * paper and a leather, a book (shapeless: recipe_shapeless()); an
     * iron ingot into nine nuggets and back. */
    { 3, 1, { BLOCK_SUGAR_CANE, BLOCK_SUGAR_CANE, BLOCK_SUGAR_CANE }, ITEM_PAPER, 3 },
    { 2, 2, { ITEM_PAPER, ITEM_PAPER, ITEM_PAPER, ITEM_LEATHER }, ITEM_BOOK, 1 },
    { 1, 1, { ITEM_IRON_INGOT }, ITEM_IRON_NUGGET, 9 },
    { 3, 3, { NU, NU, NU, NU, NU, NU, NU, NU, NU }, ITEM_IRON_INGOT, 1 },
};

#undef PL
#undef ST
#undef S
#undef SS
#undef WH
#undef IC
#undef NU

#define OWN ((int)(sizeof RECIPES_BLK / sizeof RECIPES_BLK[0]))
#define ITM ((int)(sizeof RECIPES_ITM / sizeof RECIPES_ITM[0]))
_Static_assert(sizeof RECIPES_ITM / sizeof RECIPES_ITM[0] == RECIPE_DYE_AFTER, "dye-: recipe.h's count after the dyes");

int recipe_blk_count(void)
{
    return OWN + recipe_dye_count() + ITM;
}

const Recipe *recipe_blk_at(int i)
{
    if (i < 0 || i >= recipe_blk_count())
        return NULL;
    if (i < OWN)
        return &RECIPES_BLK[i];
    i -= OWN;
    return i < recipe_dye_count() ? recipe_dye_at(i) : &RECIPES_ITM[i - recipe_dye_count()];
}
