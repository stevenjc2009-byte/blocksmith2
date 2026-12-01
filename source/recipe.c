#include "recipe.h"

#include <stddef.h>

#include "blk.h"
#include "block.h"
#include "item.h"
#include "tool.h"

#define PL RECIPE_ANY_PLANKS /* blk-: any wood's planks */
#define SA BLOCK_SAND
#define CO BLOCK_COBBLESTONE
#define ST ITEM_STICK
#define CH ITEM_CHARCOAL
#define NO BLOCK_AIR
#define WH ITEM_WHEAT
#define SR ITEM_STRING
#define DI ITEM_DIAMOND   /* fxi- */
#define OB BLOCK_OBSIDIAN /* fxi- */
/* Row 6-07: the k-th plain tool (tool.c's order: wood pickaxe, axe,
 * shovel, stone pickaxe, axe, shovel, wood hoe, stone hoe) as BASE(k);
 * its upgrades, ringed by m, with u its plain uses. */
#define BASE(k) ((k) < 6 ? ITEM_WOOD_PICKAXE + (k) : (k) == 6 ? ITEM_WOOD_HOE : ITEM_STONE_HOE)
#define UP1(m, k, u) { 3, 3, { NO, m, NO, m, BASE(k), m, NO, m, NO }, ITEM_TOOL_UP1 + (k), TOOL_UP_USES(u, 1) }
#define UP2(m, k, u) { 3, 3, { CH, m, CH, m, ITEM_TOOL_UP1 + (k), m, CH, m, CH }, ITEM_TOOL_UP2 + (k), TOOL_UP_USES(u, 2) }

/* Row 5-06: the first recipes, as in Minecraft; row 5-08 the tools, whose
 * n is a new tool's uses (tool.h: a tool's count is its uses left). The
 * special blocks (rows 5-09, 5-10) add theirs here. */
static const Recipe RECIPES[] = {
    { 1, 1, { BLOCK_LOG }, BLOCK_PLANKS, 4 },           /* an oak log: four planks (blk-: the others' own, recipe_blk.c) */
    { 1, 2, { PL, PL }, ITEM_STICK, 4 },                /* two planks, one over the other */
    { 2, 2, { SA, SA, SA, SA }, BLOCK_SANDSTONE, 1 },   /* four sand in a square */
    /* Three across the top on two sticks; two and one beside a stick on
     * another (either way round); one on two sticks. */
    { 3, 3, { PL, PL, PL, NO, ST, NO, NO, ST, NO }, ITEM_WOOD_PICKAXE, TOOL_WOOD_USES },
    { 2, 3, { PL, PL, PL, ST, NO, ST }, ITEM_WOOD_AXE, TOOL_WOOD_USES },
    { 1, 3, { PL, ST, ST }, ITEM_WOOD_SHOVEL, TOOL_WOOD_USES },
    { 3, 3, { CO, CO, CO, NO, ST, NO, NO, ST, NO }, ITEM_STONE_PICKAXE, TOOL_STONE_USES },
    { 2, 3, { CO, CO, CO, ST, NO, ST }, ITEM_STONE_AXE, TOOL_STONE_USES },
    { 1, 3, { CO, ST, ST }, ITEM_STONE_SHOVEL, TOOL_STONE_USES },
    /* Row 5-09: the special blocks, after the rest so no index moves. */
    { 2, 2, { PL, PL, PL, PL }, BLOCK_CRAFTING_TABLE, 1 },
    /* swd- group: the swords, two planks or cobblestone over a stick, as
     * Minecraft's, where sto-'s two wheat to two string was (string now
     * comes from a cobweb a sword breaks, or fishing). sto-: a rod, sticks
     * up a slant with string down the
     * side; a barrel, planks with a wooden slab top and bottom (itm-:
     * Minecraft's); an enchanting table, a book on two diamonds and four
     * obsidian (fxi-, itm-: Minecraft's). After the crafting table, so
     * its index and every one counted from the end stay put. */
    { 1, 3, { PL, PL, ST }, ITEM_WOOD_SWORD, TOOL_WOOD_USES },
    { 1, 3, { CO, CO, ST }, ITEM_STONE_SWORD, TOOL_STONE_USES },
    { 3, 3, { NO, NO, ST, NO, ST, SR, ST, NO, SR }, ITEM_FISHING_ROD, TOOL_ROD_USES },
    { 3, 3, { PL, BLOCK_OAK_SLAB, PL, PL, NO, PL, PL, BLOCK_OAK_SLAB, PL }, BLOCK_BARREL, 1 },
    { 3, 3, { NO, ITEM_BOOK, NO, DI, OB, DI, OB, OB, OB }, BLOCK_ENCHANT_TABLE, 1 }, /* fxi- */
    { 3, 3, { PL, PL, PL, PL, NO, PL, PL, PL, PL }, BLOCK_CHEST, 1 }, /* a ring of planks */
    { 3, 3, { CO, CO, CO, CO, NO, CO, CO, CO, CO }, BLOCK_FURNACE, 1 }, /* a ring of cobblestone */
    { 1, 2, { CH, ST }, BLOCK_TORCH, 4 }, /* charcoal on a stick: four torches */
    /* Row 5-10: sticks in an H, two rails and a rung: three ladders. */
    { 3, 3, { ST, NO, ST, ST, ST, ST, ST, NO, ST }, BLOCK_LADDER, 3 },
    /* Planks two wide and three high: three doors. */
    { 2, 3, { PL, PL, PL, PL, PL, PL }, BLOCK_DOOR, 3 },
    /* Three white wool (a sheep's drop, itm-) on three planks: a bed, as
     * Minecraft's. */
    { 3, 2, { BLOCK_WOOL_WHITE, BLOCK_WOOL_WHITE, BLOCK_WOOL_WHITE, PL, PL, PL }, BLOCK_BED, 1 },
    /* Row 6-03: a hoe, two across the top and two sticks under one end
     * (either way round); bread, three wheat in a row. */
    { 2, 3, { PL, PL, NO, ST, NO, ST }, ITEM_WOOD_HOE, TOOL_WOOD_USES },
    { 2, 3, { CO, CO, NO, ST, NO, ST }, ITEM_STONE_HOE, TOOL_STONE_USES },
    { 3, 1, { WH, WH, WH }, ITEM_BREAD, 1 },
    /* Row 6-06: rails, cobblestone up both sides with a stick between
     * (Minecraft's iron: this world has no ore yet); a minecart, a
     * cobblestone tub; a boat, a planks one. */
    { 3, 3, { CO, NO, CO, CO, ST, CO, CO, NO, CO }, BLOCK_RAIL, 16 },
    { 3, 2, { CO, NO, CO, CO, CO, CO }, ITEM_MINECART, 1 },
    { 3, 2, { PL, NO, PL, PL, PL, PL }, ITEM_BOAT, 1 },
    /* Row 7-10: six planks over a stick, at a crafting table: three signs.
     * Before the upgrades, so they stay last. */
    { 3, 3, { PL, PL, PL, PL, PL, PL, NO, ST, NO }, BLOCK_SIGN, 3 },
    /* cav- group: coal on a stick, four torches as charcoal makes; three
     * iron ingots across the top on two sticks, the iron pickaxe. Before
     * the upgrades too. */
    { 1, 2, { ITEM_COAL, ST }, BLOCK_TORCH, 4 },
    { 3, 3, { ITEM_IRON_INGOT, ITEM_IRON_INGOT, ITEM_IRON_INGOT, NO, ST, NO, NO, ST, NO }, ITEM_IRON_PICKAXE,
      TOOL_IRON_USES },
    /* bkt- group: three iron ingots in a V, the empty bucket. Before the
     * upgrades too. */
    { 3, 2, { ITEM_IRON_INGOT, NO, ITEM_IRON_INGOT, NO, ITEM_IRON_INGOT, NO }, ITEM_BUCKET, 1 },
    /* Row 9-08: the iron, gold and diamond swords, an ingot or gem on
     * another over a stick, as the wood and stone ones. Before the
     * upgrades too. */
    { 1, 3, { ITEM_IRON_INGOT, ITEM_IRON_INGOT, ST }, ITEM_IRON_SWORD, TOOL_IRON_SWORD_USES },
    { 1, 3, { ITEM_GOLD_INGOT, ITEM_GOLD_INGOT, ST }, ITEM_GOLD_SWORD, TOOL_GOLD_SWORD_USES },
    { 1, 3, { DI, DI, ST }, ITEM_DIAMOND_SWORD, TOOL_DIAMOND_SWORD_UNITS },
    /* Row 6-07: upgrades, at a crafting table only. A tool ringed by four
     * of what it is made of (planks or cobblestone) goes up a level; an
     * upgraded one ringed again, with charcoal in the corners, goes up the
     * last. Each makes a new tool, its uses full. */
    UP1(PL, 0, TOOL_WOOD_USES),  UP1(PL, 1, TOOL_WOOD_USES),  UP1(PL, 2, TOOL_WOOD_USES),
    UP1(CO, 3, TOOL_STONE_USES), UP1(CO, 4, TOOL_STONE_USES), UP1(CO, 5, TOOL_STONE_USES),
    UP1(PL, 6, TOOL_WOOD_USES),  UP1(CO, 7, TOOL_STONE_USES),
    UP2(PL, 0, TOOL_WOOD_USES),  UP2(PL, 1, TOOL_WOOD_USES),  UP2(PL, 2, TOOL_WOOD_USES),
    UP2(CO, 3, TOOL_STONE_USES), UP2(CO, 4, TOOL_STONE_USES), UP2(CO, 5, TOOL_STONE_USES),
    UP2(PL, 6, TOOL_WOOD_USES),  UP2(CO, 7, TOOL_STONE_USES),
};

#undef PL
#undef SA
#undef CO
#undef ST
#undef CH
#undef NO
#undef WH
#undef SR
#undef BASE
#undef UP1
#undef UP2

#define PLAIN ((int)(sizeof RECIPES / sizeof RECIPES[0]))

int recipe_count(void)
{
    return PLAIN + recipe_shape_count() + recipe_blk_count(); /* shp-: the shaped blocks' after; blk-: its own last */
}

const Recipe *recipe_at(int i)
{
    if (i >= PLAIN + recipe_shape_count())
        return recipe_blk_at(i - PLAIN - recipe_shape_count());
    if (i >= PLAIN)
        return recipe_shape_at(i - PLAIN);
    return i >= 0 ? &RECIPES[i] : NULL;
}

static int is_log(int id)
{
    return id == BLOCK_LOG || id == BLOCK_BIRCH_LOG || id == BLOCK_SPRUCE_LOG ||
           id == BLOCK_DARK_OAK_LOG || id == BLOCK_JUNGLE_LOG || id == BLOCK_ACACIA_LOG;
}

static int is_flower(int id)
{
    return id == BLOCK_DANDELION || id == BLOCK_POPPY || id == BLOCK_OXEYE_DAISY || id == BLOCK_BLUE_ORCHID;
}

int recipe_fills(int want, int got)
{
    if (want == RECIPE_ANY_FLOWER) /* row 5-10 */
        return is_flower(got);
    if (want == RECIPE_ANY_PLANKS) /* blk- */
        return blk_is_planks(got);
    return want == RECIPE_ANY_LOG ? is_log(got) : want == got;
}

/* Does the box from (x0, y0) hold r's shape, or with mirror its shape
 * turned left to right (row 5-08)? */
static int box_holds(const Recipe *r, const int grid[CRAFT_CELLS], int x0, int y0, int mirror)
{
    int x, y;

    for (y = 0; y < r->h; y++)
        for (x = 0; x < r->w; x++)
            if (!recipe_fills(r->cell[y * r->w + (mirror ? r->w - 1 - x : x)],
                              grid[(y0 + y) * CRAFT_SIDE + x0 + x]))
                return 0;
    return 1;
}

/* itm-: does the grid hold just r's cells, anywhere in it (a shapeless
 * recipe)? Each of r's cells takes a different one of the grid's. */
static int holds_any(const Recipe *r, const int grid[CRAFT_CELLS])
{
    int used[CRAFT_CELLS] = { 0 }, i, k, want = 0, got = 0;

    for (k = 0; k < CRAFT_CELLS; k++)
        got += grid[k] != BLOCK_AIR;
    for (i = 0; i < r->w * r->h; i++) {
        if (r->cell[i] == BLOCK_AIR)
            continue;
        want++;
        for (k = 0; k < CRAFT_CELLS; k++)
            if (!used[k] && grid[k] != BLOCK_AIR && recipe_fills(r->cell[i], grid[k]))
                break;
        if (k == CRAFT_CELLS)
            return 0;
        used[k] = 1;
    }
    return want == got;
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
        const Recipe *r = recipe_at(i);

        if (recipe_shapeless(r)) {
            if (holds_any(r, grid))
                return r;
            continue;
        }
        if (r->w != x1 - x0 + 1 || r->h != y1 - y0 + 1)
            continue;
        if (box_holds(r, grid, x0, y0, 0) || box_holds(r, grid, x0, y0, 1))
            return r;
    }
    return NULL;
}

int recipe_shapeless(const Recipe *r)
{
    return r != NULL && ((r->out == ITEM_BOOK && r->w == 2 && r->h == 2) || /* itm-: Minecraft's book */
                         recipe_dye_shapeless(r)); /* dye-: the mixes and the wool */
}
