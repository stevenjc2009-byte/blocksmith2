#include "furnace.h"

#include "achieve.h"
#include "blk.h"
#include "block.h"
#include "enchant.h"
#include "item.h"
#include "item_more.h"
#include "recipe.h"
#include "shape.h"
#include "stats.h"
#include "tool.h"

/* A furnace's fire and cooking (furnace.h). */

#define STEP_MS 1000 /* longer times are stepped in pieces this long */

int furnace_fuel_ms(int id)
{
    if (recipe_fills(RECIPE_ANY_LOG, id))
        return 15000;
    /* Every wooden tool, the hoe and upgrades too (row 6-07); fxi-: not the
     * rod, and not an enchanted one (worth keeping). */
    if (tool_wooden(id) && tool_kind(id) != TOOL_NONE && ench_kind(id) == ENCH_NONE)
        return 10000;
    if (shape_kind(id) != SHAPE_NONE && shape_base(id) == BLOCK_PLANKS) /* shp-: wooden, a slab half */
        return shape_kind(id) == SHAPE_SLAB ? 7500 : 15000;
    if (blk_is_planks(id)) /* blk-: any wood's */
        return 15000;
    if (block_is_sapling(id)) /* blk- */
        return 5000;
    switch (id) {
    case BLOCK_BOOKSHELF: /* blk- */
    case BLOCK_CRAFTING_TABLE:
    case BLOCK_CHEST:
    case BLOCK_LADDER: /* row 5-10 */
    case BLOCK_BARREL: /* sto- */
        return 15000;
    case BLOCK_DOOR: /* row 5-10 */
        return 10000;
    case ITEM_STICK:
        return 5000;
    case ITEM_CHARCOAL:
    case ITEM_COAL: /* cav- group: as long as charcoal, as in Minecraft */
        return 80000;
    case BLOCK_COAL_BLOCK: /* BLK-17: ten coal */
        return FURNACE_FUEL_MAX_MS;
    default:
        return 0;
    }
}

int furnace_result(int id)
{
    if (id == BLOCK_COBBLESTONE)
        return BLOCK_STONE;
    if (id == BLOCK_SAND || id == BLOCK_RED_SAND)
        return BLOCK_GLASS; /* row 5-10 */
    if (id == BLOCK_STONE) /* blk- */
        return BLOCK_SMOOTH_STONE;
    if (id == BLOCK_STONE_BRICKS) /* blk- */
        return BLOCK_CRACKED_STONE_BRICKS;
    if (id == BLOCK_CLAY) /* blk- */
        return BLOCK_TERRACOTTA;
    if (id == ITEM_RAW_PORK)
        return ITEM_COOKED_PORK; /* row 6-01e */
    if (id == ITEM_RAW_BEEF)
        return ITEM_COOKED_BEEF; /* row 6-01f */
    if (id == ITEM_RAW_MUTTON)
        return ITEM_COOKED_MUTTON; /* row 6-01g */
    if (id == ITEM_RAW_CHICKEN)
        return ITEM_COOKED_CHICKEN; /* row 6-01h */
    if (id == ITEM_RAW_FISH)
        return ITEM_COOKED_FISH; /* sto- */
    if (id == BLOCK_IRON_ORE)
        return ITEM_IRON_INGOT; /* cav- group */
    if (id == BLOCK_GOLD_ORE)
        return ITEM_GOLD_INGOT;
    if (id == BLOCK_CACTUS)
        return ITEM_DYE_GREEN; /* dye- */
    if (item_more_cook(id) != BLOCK_AIR)
        return item_more_cook(id); /* ITM-12: salmon */
    return recipe_fills(RECIPE_ANY_LOG, id) ? ITEM_CHARCOAL : BLOCK_AIR;
}

int furnace_cook_ms(int id)
{
    if (id == ITEM_RAW_PORK || id == ITEM_RAW_BEEF || id == ITEM_RAW_MUTTON || id == ITEM_RAW_CHICKEN ||
        id == ITEM_RAW_FISH || item_more_cook(id) != BLOCK_AIR)
        return FURNACE_COOK_FOOD_MS;
    if (id == BLOCK_IRON_ORE || id == BLOCK_GOLD_ORE)
        return FURNACE_COOK_ORE_MS;
    return FURNACE_COOK_MS;
}

bool furnace_slot_ok(int slot, int was, int was_n, int id, int n)
{
    switch (slot) {
    case FURNACE_IN:
        return true;
    case FURNACE_FUEL:
        return id == BLOCK_AIR || furnace_fuel_ms(id) > 0;
    case FURNACE_OUT:
        return id == BLOCK_AIR || (id == was && n <= was_n);
    default:
        return id == BLOCK_AIR;
    }
}

/* May b cook one more: what it holds cooks, and its output slot is empty
 * or holds the same with room for one more? */
static bool can_cook(const Box *b)
{
    int out = furnace_result(b->block[FURNACE_IN]);

    if (out == BLOCK_AIR)
        return false;
    return b->block[FURNACE_OUT] == BLOCK_AIR
           || (b->block[FURNACE_OUT] == out && b->count[FURNACE_OUT] < item_count_max(out));
}

/* One less in slot s; a tool (its count being its uses) goes whole. */
static void take_one(Box *b, int s)
{
    if (tool_is(b->block[s]) || --b->count[s] <= 0) {
        b->block[s] = BLOCK_AIR;
        b->count[s] = 0;
    }
}

/* One thing cooked: one less to cook, one more come out. */
static void cook_one(Box *b)
{
    int out = furnace_result(b->block[FURNACE_IN]);

    take_one(b, FURNACE_IN);
    if (b->block[FURNACE_OUT] == BLOCK_AIR) {
        b->block[FURNACE_OUT] = out;
        b->count[FURNACE_OUT] = 1;
    } else {
        b->count[FURNACE_OUT]++;
    }
    achieve_earn(achieve_live(), ACHIEVE_COOK); /* row 7-07 */
    stats_bump(STATS_COOKED, 1); /* MECH-24 */
}

static void step(Box *b, int ms)
{
    bool cook = can_cook(b);
    int fuel = furnace_fuel_ms(b->block[FURNACE_FUEL]);

    b->burn = b->burn > ms ? b->burn - ms : 0;
    if (b->burn == 0 && cook && fuel > 0) {
        b->burn = b->burn_max = fuel;
        take_one(b, FURNACE_FUEL);
    }
    if (b->burn > 0 && cook) {
        int need = furnace_cook_ms(b->block[FURNACE_IN]); /* MECH-12 */

        b->cook += ms;
        if (b->cook >= need) {
            b->cook -= need; /* what went over counts: as quick at any frame rate */
            if (b->cook >= need)
                b->cook = 0; /* a slow thing's time swapped for a quick one: no two at once */
            cook_one(b);
        }
    } else if (b->burn > 0) {
        b->cook = 0;
    } else {
        b->cook = b->cook > 2 * ms ? b->cook - 2 * ms : 0;
    }
}

void furnace_step(Box *b, int ms)
{
    while (ms > 0) {
        int d = ms > STEP_MS ? STEP_MS : ms;

        step(b, d);
        ms -= d;
    }
}

void furnace_tick(World *w, int ms)
{
    int i;

    for (i = 0; i < BOX_MAX; i++) {
        Box *b = &w->boxes.box[i];

        if (b->used && block_is_furnace(world_get(w, b->x, b->y, b->z)))
            furnace_step(b, ms);
    }
}
