#include "recipe.h"

#include <stddef.h>

#include "block.h"
#include "item.h"

/* The build picks' recipes (recipe.h), Minecraft's shapes: after the
 * v0.4.0 item picks', inside the v0.4.0 blocks' (recipe_more.c), so no
 * index counted from either end of the list moves. */

#define PL RECIPE_ANY_PLANKS
#define CB BLOCK_COBBLESTONE
#define IN ITEM_IRON_INGOT
#define RD BLOCK_RED_DUST
#define NO BLOCK_AIR
#define WW BLOCK_WOOL_WHITE
#define ST ITEM_STICK

static const Recipe RECIPES_BUILD[] = {
    /* BUILD-5: three planks over cobblestone round an iron ingot over red dust */
    { 3, 3, { PL, PL, PL, CB, ITEM_IRON_INGOT, CB, CB, BLOCK_RED_DUST, CB }, BLOCK_PISTON, 1 },
    /* BUILD-6: five iron round a chest; cobblestone round red dust at the
     * bottom; planks round red dust */
    { 3, 3, { IN, NO, IN, IN, BLOCK_CHEST, IN, NO, IN, NO }, BLOCK_HOPPER, 1 },
    { 3, 3, { CB, CB, CB, CB, NO, CB, CB, RD, CB }, BLOCK_DROPPER, 1 },
    { 3, 3, { PL, PL, PL, PL, RD, PL, PL, PL, PL }, BLOCK_NOTE_BLOCK, 1 },
    /* BUILD-4: six white wool over a stick; eight sticks round leather */
    { 3, 3, { WW, WW, WW, WW, WW, WW, NO, ST, NO }, BLOCK_BANNER, 1 },
    { 3, 3, { ST, ST, ST, ST, ITEM_LEATHER, ST, ST, ST, ST }, BLOCK_ITEM_FRAME, 1 },
};

#undef PL
#undef CB
#undef IN
#undef RD
#undef NO
#undef WW
#undef ST

#define COUNT ((int)(sizeof RECIPES_BUILD / sizeof RECIPES_BUILD[0]))

int recipe_build_count(void)
{
    return COUNT;
}

const Recipe *recipe_build_at(int i)
{
    return i >= 0 && i < COUNT ? &RECIPES_BUILD[i] : NULL;
}
