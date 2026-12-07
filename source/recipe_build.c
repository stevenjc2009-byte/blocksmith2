#include "recipe.h"

#include <stddef.h>

#include "block.h"
#include "item.h"

/* The build picks' recipes (recipe.h), Minecraft's shapes: after the
 * v0.4.0 item picks', inside the v0.4.0 blocks' (recipe_more.c), so no
 * index counted from either end of the list moves. */

#define PL RECIPE_ANY_PLANKS
#define CB BLOCK_COBBLESTONE

static const Recipe RECIPES_BUILD[] = {
    /* BUILD-5: three planks over cobblestone round an iron ingot over red dust */
    { 3, 3, { PL, PL, PL, CB, ITEM_IRON_INGOT, CB, CB, BLOCK_RED_DUST, CB }, BLOCK_PISTON, 1 },
};

#undef PL
#undef CB

#define COUNT ((int)(sizeof RECIPES_BUILD / sizeof RECIPES_BUILD[0]))

int recipe_build_count(void)
{
    return COUNT;
}

const Recipe *recipe_build_at(int i)
{
    return i >= 0 && i < COUNT ? &RECIPES_BUILD[i] : NULL;
}
