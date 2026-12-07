#include "recipe.h"

#include <stddef.h>

#include "block.h"
#include "crops.h"
#include "item.h"
#include "snow.h"
#include "tool.h"

/* The PLAY- group's recipes (recipe.h): the armor, then (PLAY-2) the bow
 * and arrows. Inside the blk- group's, after the v0.4.0 blocks' and before
 * the dyes, so no index counted from either end moves. */

#define A BLOCK_AIR

/* Minecraft's shapes: five of the stuff make a helmet, eight a
 * chestplate, seven leggings, four boots. */
#define ARMOR(m, helmet, chest, legs, boots)                                         \
    { 3, 2, { m, m, m, m, A, m }, helmet, 1 },                                       \
    { 3, 3, { m, A, m, m, m, m, m, m, m }, chest, 1 },                               \
    { 3, 3, { m, m, m, m, A, m, m, A, m }, legs, 1 },                                \
    { 3, 2, { m, A, m, m, A, m }, boots, 1 }

static const Recipe RECIPES_PLAY[] = {
    ARMOR(ITEM_LEATHER, ITEM_ARMOR + 0, ITEM_ARMOR + 1, ITEM_ARMOR + 2, ITEM_ARMOR + 3),
    ARMOR(ITEM_IRON_INGOT, ITEM_ARMOR + 4, ITEM_ARMOR + 5, ITEM_ARMOR + 6, ITEM_ARMOR + 7),
    ARMOR(ITEM_DIAMOND, ITEM_ARMOR + 8, ITEM_ARMOR + 9, ITEM_ARMOR + 10, ITEM_ARMOR + 11),
    /* Minecraft's bow: three sticks down the left, three string down the right, the left's middle out. */
    { 3, 3, { A, ITEM_STICK, ITEM_STRING, ITEM_STICK, A, ITEM_STRING, A, ITEM_STICK, ITEM_STRING }, ITEM_BOW, 1 },
    /* four arrows: a flint over a stick over a feather */
    { 1, 3, { ITEM_FLINT, ITEM_STICK, ITEM_FEATHER }, ITEM_ARROW, 4 },
    /* PLAY-3: flint and steel: an iron ingot beside a flint (either side: a shape matches turned too) */
    { 2, 1, { ITEM_IRON_INGOT, ITEM_FLINT }, ITEM_FLINT_STEEL, TOOL_FLINT_STEEL_USES },
    /* PLAY-7: a bone ground to bone meal */
    { 1, 1, { ITEM_BONE }, ITEM_BONE_MEAL, BONE_MEAL_PER_BONE },
    /* ITM-1: shears: two iron ingots corner to corner (either way: a shape matches turned too) */
    { 2, 2, { ITEM_IRON_INGOT, A, A, ITEM_IRON_INGOT }, ITEM_SHEARS, TOOL_SHEARS_USES },
    /* PLAY-8: a brewing stand: an iron ingot over three cobblestone */
    { 3, 2, { A, ITEM_IRON_INGOT, A, BLOCK_COBBLESTONE, BLOCK_COBBLESTONE, BLOCK_COBBLESTONE }, BLOCK_BREWING_STAND, 1 },
    /* PLAY-9: an anvil: three iron blocks over an ingot over three ingots */
    { 3, 3, { BLOCK_IRON_BLOCK, BLOCK_IRON_BLOCK, BLOCK_IRON_BLOCK, A, ITEM_IRON_INGOT, A, ITEM_IRON_INGOT,
              ITEM_IRON_INGOT, ITEM_IRON_INGOT }, BLOCK_ANVIL, 1 },
    /* WORLD-3: four snowballs make a snow block; three snow blocks in a row, six layers */
    { 2, 2, { ITEM_SNOWBALL, ITEM_SNOWBALL, ITEM_SNOWBALL, ITEM_SNOWBALL }, BLOCK_SNOW, 1 },
    { 3, 1, { BLOCK_SNOW, BLOCK_SNOW, BLOCK_SNOW }, BLOCK_SNOW_LAYER, SNOW_LAYERS_MADE },
};

#undef ARMOR
#undef A

#define COUNT ((int)(sizeof RECIPES_PLAY / sizeof RECIPES_PLAY[0]))

int recipe_play_count(void)
{
    return COUNT;
}

const Recipe *recipe_play_at(int i)
{
    return i >= 0 && i < COUNT ? &RECIPES_PLAY[i] : NULL;
}
