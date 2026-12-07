#include "test.h"
#include "test_mech.h"

#include <string.h>

#include "furnace.h"
#include "furnace_ui.h"
#include "item.h"

/* MECH-12: what a furnace cooks takes its own time (furnace_cook_ms()):
 * meat and fish are quick, ore is slow, the rest as it was. */

static Box s_b;

static int cooked_after(int in, int ms_each, int steps)
{
    int k;

    memset(&s_b, 0, sizeof s_b);
    s_b.block[FURNACE_IN] = in;
    s_b.count[FURNACE_IN] = 2;
    s_b.block[FURNACE_FUEL] = ITEM_COAL;
    s_b.count[FURNACE_FUEL] = 1;
    for (k = 0; k < steps; k++)
        furnace_step(&s_b, ms_each);
    return s_b.count[FURNACE_OUT];
}

void test_mech_cook(void)
{
    CHECK_EQ_INT(furnace_cook_ms(ITEM_RAW_PORK), FURNACE_COOK_FOOD_MS);
    CHECK_EQ_INT(furnace_cook_ms(ITEM_RAW_BEEF), FURNACE_COOK_FOOD_MS);
    CHECK_EQ_INT(furnace_cook_ms(ITEM_RAW_MUTTON), FURNACE_COOK_FOOD_MS);
    CHECK_EQ_INT(furnace_cook_ms(ITEM_RAW_CHICKEN), FURNACE_COOK_FOOD_MS);
    CHECK_EQ_INT(furnace_cook_ms(ITEM_RAW_FISH), FURNACE_COOK_FOOD_MS);
    CHECK_EQ_INT(furnace_cook_ms(ITEM_RAW_SALMON), FURNACE_COOK_FOOD_MS);
    CHECK_EQ_INT(furnace_cook_ms(BLOCK_IRON_ORE), FURNACE_COOK_ORE_MS);
    CHECK_EQ_INT(furnace_cook_ms(BLOCK_GOLD_ORE), FURNACE_COOK_ORE_MS);
    CHECK_EQ_INT(furnace_cook_ms(BLOCK_COBBLESTONE), FURNACE_COOK_MS);
    CHECK_EQ_INT(furnace_cook_ms(BLOCK_AIR), FURNACE_COOK_MS);
    CHECK_EQ_INT(FURNACE_COOK_FOOD_MS < FURNACE_COOK_MS && FURNACE_COOK_MS < FURNACE_COOK_ORE_MS, 1);
    CHECK_EQ_INT(FURNACE_COOK_ORE_MS <= FURNACE_COOK_MAX_MS, 1);
    /* Pork is done in its time, not a step sooner; ore not before its own. */
    CHECK_EQ_INT(cooked_after(ITEM_RAW_PORK, 1000, FURNACE_COOK_FOOD_MS / 1000 - 1), 0);
    CHECK_EQ_INT(cooked_after(ITEM_RAW_PORK, 1000, FURNACE_COOK_FOOD_MS / 1000), 1);
    CHECK_EQ_INT(cooked_after(BLOCK_IRON_ORE, 1000, FURNACE_COOK_MS / 1000), 0);
    CHECK_EQ_INT(cooked_after(BLOCK_IRON_ORE, 1000, FURNACE_COOK_ORE_MS / 1000 - 1), 0);
    CHECK_EQ_INT(cooked_after(BLOCK_IRON_ORE, 1000, FURNACE_COOK_ORE_MS / 1000), 1);
    CHECK_EQ_INT(cooked_after(BLOCK_COBBLESTONE, 1000, FURNACE_COOK_MS / 1000), 1);
    /* Ore nearly done, swapped for meat: one is cooked, not two in two steps. */
    memset(&s_b, 0, sizeof s_b);
    s_b.block[FURNACE_IN] = ITEM_RAW_PORK;
    s_b.count[FURNACE_IN] = 3;
    s_b.block[FURNACE_FUEL] = ITEM_COAL;
    s_b.count[FURNACE_FUEL] = 1;
    s_b.cook = FURNACE_COOK_ORE_MS - 1000;
    furnace_step(&s_b, 1000);
    furnace_step(&s_b, 1000);
    CHECK_EQ_INT(s_b.count[FURNACE_OUT], 1);
    /* The arrow fills by the thing's own time, and full is full. */
    memset(&s_b, 0, sizeof s_b);
    s_b.block[FURNACE_IN] = ITEM_RAW_PORK;
    s_b.count[FURNACE_IN] = 1;
    s_b.cook = FURNACE_COOK_FOOD_MS / 2;
    CHECK_EQ_INT(furnace_ui_arrow(&s_b), FURNACE_UI_ARROW_W / 2);
    s_b.block[FURNACE_IN] = BLOCK_IRON_ORE;
    s_b.cook = FURNACE_COOK_ORE_MS / 2;
    CHECK_EQ_INT(furnace_ui_arrow(&s_b), FURNACE_UI_ARROW_W / 2);
}
