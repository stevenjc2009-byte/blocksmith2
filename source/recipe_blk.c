#include "recipe.h"

#include <stddef.h>

#include "block.h"
#include "item.h"

/* The blk- group's recipes (blk.h), after recipe.c's own, the upgrades
 * included, so no older index moves. Its colours of wool are white wool
 * and one or two flowers (this world has no dyes): Minecraft's dye colours
 * mixed the same way, with a cactus for green, charcoal for black and dirt
 * for brown. */

#define PL RECIPE_ANY_PLANKS
#define ST ITEM_STICK
#define S BLOCK_STONE
#define SS BLOCK_SANDSTONE
#define WH ITEM_WHEAT
#define IC BLOCK_ICE
#define NU ITEM_IRON_NUGGET /* itm- */
#define W BLOCK_WOOL_WHITE
#define YE BLOCK_DANDELION
#define RE BLOCK_POPPY
#define LG BLOCK_OXEYE_DAISY
#define LB BLOCK_BLUE_ORCHID
#define GR BLOCK_CACTUS
#define BK ITEM_CHARCOAL
#define BR BLOCK_DIRT
#define DYE1(a, out) { 2, 1, { W, a }, out, 1 }
#define DYE2(a, b, out) { 3, 1, { a, W, b }, out, 2 }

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
    /* Wool: white wool beside one flower (or a cactus, charcoal, dirt);
     * between two for the mixed colours, two of it; magenta from three. */
    DYE1(YE, BLOCK_WOOL_YELLOW),
    DYE1(RE, BLOCK_WOOL_RED),
    DYE1(LG, BLOCK_WOOL_LIGHT_GRAY),
    DYE1(LB, BLOCK_WOOL_LIGHT_BLUE),
    DYE1(GR, BLOCK_WOOL_GREEN),
    DYE1(BK, BLOCK_WOOL_BLACK),
    DYE1(BR, BLOCK_WOOL_BROWN),
    DYE2(YE, RE, BLOCK_WOOL_ORANGE),
    DYE2(RE, LG, BLOCK_WOOL_PINK),
    DYE2(GR, LG, BLOCK_WOOL_LIME),
    DYE2(BK, LG, BLOCK_WOOL_GRAY),
    DYE2(LB, GR, BLOCK_WOOL_CYAN),
    DYE2(RE, LB, BLOCK_WOOL_PURPLE),
    DYE2(LB, BK, BLOCK_WOOL_BLUE),
    { 2, 2, { W, RE, LB, LG }, BLOCK_WOOL_MAGENTA, 1 },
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
#undef W
#undef YE
#undef RE
#undef LG
#undef LB
#undef GR
#undef BK
#undef BR
#undef DYE1
#undef DYE2

int recipe_blk_count(void)
{
    return (int)(sizeof RECIPES_BLK / sizeof RECIPES_BLK[0]);
}

const Recipe *recipe_blk_at(int i)
{
    return i >= 0 && i < recipe_blk_count() ? &RECIPES_BLK[i] : NULL;
}
