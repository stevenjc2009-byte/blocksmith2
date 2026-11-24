#include "recipe.h"

#include <stddef.h>

#include "block.h"
#include "item.h"

#define PL BLOCK_PLANKS
#define SA BLOCK_SAND

/* Row 5-06: the first recipes, as in Minecraft. Tools (row 5-08) and the
 * special blocks (rows 5-09, 5-10) add theirs here. */
static const Recipe RECIPES[] = {
    { 1, 1, { RECIPE_ANY_LOG }, BLOCK_PLANKS, 4 },      /* a log: four planks */
    { 1, 2, { PL, PL }, ITEM_STICK, 4 },                /* two planks, one over the other */
    { 2, 2, { SA, SA, SA, SA }, BLOCK_SANDSTONE, 1 },   /* four sand in a square */
};

#undef PL
#undef SA

int recipe_count(void)
{
    return (int)(sizeof RECIPES / sizeof RECIPES[0]);
}

const Recipe *recipe_at(int i)
{
    return i >= 0 && i < recipe_count() ? &RECIPES[i] : NULL;
}

static int is_log(int id)
{
    return id == BLOCK_LOG || id == BLOCK_BIRCH_LOG || id == BLOCK_SPRUCE_LOG ||
           id == BLOCK_DARK_OAK_LOG || id == BLOCK_JUNGLE_LOG || id == BLOCK_ACACIA_LOG;
}

int recipe_fills(int want, int got)
{
    return want == RECIPE_ANY_LOG ? is_log(got) : want == got;
}

/* Does the box from (x0, y0) hold r's shape? */
static int box_holds(const Recipe *r, const int grid[CRAFT_CELLS], int x0, int y0)
{
    int x, y;

    for (y = 0; y < r->h; y++)
        for (x = 0; x < r->w; x++)
            if (!recipe_fills(r->cell[y * r->w + x], grid[(y0 + y) * CRAFT_SIDE + x0 + x]))
                return 0;
    return 1;
}

const Recipe *recipe_match(const int grid[CRAFT_CELLS])
{
    int i, x, y, x0 = CRAFT_SIDE, y0 = CRAFT_SIDE, x1 = -1, y1 = -1;

    for (y = 0; y < CRAFT_SIDE; y++) /* the box round what the grid holds */
        for (x = 0; x < CRAFT_SIDE; x++)
            if (grid[y * CRAFT_SIDE + x] != BLOCK_AIR) {
                x0 = x < x0 ? x : x0;
                y0 = y < y0 ? y : y0;
                x1 = x > x1 ? x : x1;
                y1 = y > y1 ? y : y1;
            }
    if (x1 < 0)
        return NULL; /* an empty grid */
    for (i = 0; i < recipe_count(); i++) {
        const Recipe *r = &RECIPES[i];

        if (r->w != x1 - x0 + 1 || r->h != y1 - y0 + 1)
            continue;
        if (box_holds(r, grid, x0, y0))
            return r;
    }
    return NULL;
}
