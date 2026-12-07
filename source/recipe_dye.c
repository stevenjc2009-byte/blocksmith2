#include "recipe.h"

#include <stddef.h>
#include <stdint.h>

#include "block.h"
#include "item.h"

/* dye- group: Minecraft Java's dyes (1.14 on: each source crafts into its
 * dye, lapis lazuli into blue dye as the ink sac into black and cocoa
 * beans into brown), the dyes mixed, and a dye with white wool for each
 * colour of wool. They take the old stand-in wool recipes' place (flowers,
 * a cactus, charcoal and dirt beside white wool). Every one with more
 * than one cell is shapeless (recipe_dye_shapeless()), as Minecraft's are.
 * Green dye is a cactus smelted (furnace.c). */

#define D(c) (ITEM_DYE_WHITE + (BLOCK_WOOL_##c - BLOCK_WOOL_WHITE)) /* the dye of a wool colour */
#define SRC(id, c) { 1, 1, { id }, D(c), 1 }
#define MIX2(a, b, c) { 2, 1, { D(a), D(b) }, D(c), 2 }
#define WOOL(c) { 2, 1, { D(c), BLOCK_WOOL_WHITE }, BLOCK_WOOL_##c, 1 }

static const Recipe RECIPES_DYE[] = {
    /* A flower, an ink sac, cocoa beans or lapis lazuli: one dye. */
    SRC(BLOCK_DANDELION, YELLOW),
    SRC(BLOCK_POPPY, RED),
    SRC(BLOCK_BLUE_ORCHID, LIGHT_BLUE),
    SRC(BLOCK_OXEYE_DAISY, LIGHT_GRAY),
    SRC(BLOCK_LILY_OF_THE_VALLEY, WHITE),
    SRC(BLOCK_TULIP, ORANGE), /* BLK-18 */
    SRC(BLOCK_ALLIUM, MAGENTA),
    SRC(BLOCK_CORNFLOWER, BLUE),
    SRC(BLOCK_SUNFLOWER, YELLOW),
    SRC(ITEM_INK_SAC, BLACK),
    SRC(ITEM_COCOA_BEANS, BROWN),
    SRC(ITEM_LAPIS_LAZULI, BLUE),
    /* Two dyes mixed: two of the new one. */
    MIX2(RED, YELLOW, ORANGE),
    MIX2(RED, WHITE, PINK),
    MIX2(GREEN, WHITE, LIME),
    MIX2(BLACK, WHITE, GRAY),
    MIX2(GRAY, WHITE, LIGHT_GRAY),
    MIX2(BLUE, GREEN, CYAN),
    MIX2(RED, BLUE, PURPLE),
    MIX2(BLUE, WHITE, LIGHT_BLUE),
    MIX2(PURPLE, PINK, MAGENTA),
    /* Blue, two red and white: four magenta. */
    { 2, 2, { D(BLUE), D(RED), D(RED), D(WHITE) }, D(MAGENTA), 4 },
    /* A dye and white wool: that colour of wool (white dye has nothing to do). */
    WOOL(ORANGE),
    WOOL(MAGENTA),
    WOOL(LIGHT_BLUE),
    WOOL(YELLOW),
    WOOL(LIME),
    WOOL(PINK),
    WOOL(GRAY),
    WOOL(LIGHT_GRAY),
    WOOL(CYAN),
    WOOL(PURPLE),
    WOOL(BLUE),
    WOOL(BROWN),
    WOOL(GREEN),
    WOOL(RED),
    WOOL(BLACK),
};

#undef D
#undef SRC
#undef MIX2
#undef WOOL

#define COUNT ((int)(sizeof RECIPES_DYE / sizeof RECIPES_DYE[0]))

int recipe_dye_count(void)
{
    return COUNT;
}

const Recipe *recipe_dye_at(int i)
{
    return i >= 0 && i < COUNT ? &RECIPES_DYE[i] : NULL;
}

int recipe_dye_shapeless(const Recipe *r)
{
    uintptr_t p = (uintptr_t)r;

    return p >= (uintptr_t)&RECIPES_DYE[0] && p < (uintptr_t)&RECIPES_DYE[COUNT] && r->w * r->h > 1;
}
