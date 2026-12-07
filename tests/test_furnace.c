#include <stdint.h>
#include <string.h>

#include "block.h"
#include "enchant.h"
#include "furnace.h"
#include "hotbar.h"
#include "item.h"
#include "recipe.h"
#include "test.h"
#include "tool.h"

/* Row 5-09 (third part): the furnace. What burns and for how long, what
 * cooks into what, its fire and cooking stepped through time, and only
 * furnaces in the world cooking. The block and charcoal are
 * test_furnace_block.c's, its screen test_furnace_ui.c's. */

static World s_w;

/* An empty furnace's Box, then what it holds: in, fuel, out (n each). */
static void fill(Box *b, int in, int in_n, int fuel, int fuel_n, int out, int out_n)
{
    memset(b, 0, sizeof *b);
    b->used = true;
    b->block[FURNACE_IN] = in;
    b->count[FURNACE_IN] = in_n;
    b->block[FURNACE_FUEL] = fuel;
    b->count[FURNACE_FUEL] = fuel_n;
    b->block[FURNACE_OUT] = out;
    b->count[FURNACE_OUT] = out_n;
}

static int has(const Box *b, int s, int id, int n)
{
    return b->block[s] == id && b->count[s] == n;
}

static void test_tables(void)
{
    int id, logs = 0, fuels = 0, cooks = 0, over = 0;

    for (id = -3; id < ITEM_END + 2; id++) {
        int log = recipe_fills(RECIPE_ANY_LOG, id) != 0;

        logs += log;
        fuels += furnace_fuel_ms(id) > 0;
        cooks += furnace_result(id) != BLOCK_AIR;
        over += furnace_fuel_ms(id) > FURNACE_FUEL_MAX_MS || furnace_fuel_ms(id) < 0;
        if (log) {
            CHECK_EQ_INT(furnace_fuel_ms(id), 15000);
            CHECK_EQ_INT(furnace_result(id), ITEM_CHARCOAL);
        }
    }
    CHECK_EQ_INT(logs, 6);
    CHECK_EQ_INT(fuels, 6 + 10 + 9 + 5 + 1 + 1 + 5 + 6 + 1 + 1 + 1); /* BLK-17: the coal block; swd-: the wood sword; blk-: 5 planks, 6 saplings, the bookshelf; cav- group: coal; shp-: the oak stairs, slab, trapdoor, fence and gate; sto-: the barrel (fxi-: not the rod, nor any enchanted tool);  row 6-07: the wood hoe and 8 wood upgrades; the logs, planks, the table, the chest, 3 tools, sticks, charcoal, the ladder and the door (5-10) */
    CHECK_EQ_INT(cooks, 6 + 8 + 2 + 3 + 1 + 1 + 1 + 1); /* WORLD-5: raw rabbit */ /* PLAY-7: the potato */ /* ITM-12: raw salmon */ /* dye-: the cactus, green dye */ /* blk-: stone, stone bricks, clay; cav- group: iron and gold ore; sto-: raw fish;  the logs, cobblestone, sand and red sand (row 5-10), raw pork (6-01e), beef (6-01f), mutton (6-01g), chicken (6-01h) */
    CHECK_EQ_INT(furnace_result(ITEM_RAW_FISH), ITEM_COOKED_FISH); /* sto- */
    CHECK_EQ_INT(furnace_result(ITEM_COOKED_FISH), BLOCK_AIR);
    CHECK_EQ_INT(furnace_fuel_ms(ITEM_COAL), 80000); /* as before */
    CHECK_EQ_INT(furnace_fuel_ms(BLOCK_COAL_BLOCK), 10 * furnace_fuel_ms(ITEM_COAL)); /* BLK-17: ten coal */
    CHECK_EQ_INT(furnace_fuel_ms(BLOCK_COAL_BLOCK), FURNACE_FUEL_MAX_MS);
    CHECK_EQ_INT(furnace_result(BLOCK_IRON_ORE), ITEM_IRON_INGOT);
    CHECK_EQ_INT(furnace_result(BLOCK_GOLD_ORE), ITEM_GOLD_INGOT);
    CHECK_EQ_INT(furnace_result(ITEM_RAW_CHICKEN), ITEM_COOKED_CHICKEN);
    CHECK_EQ_INT(furnace_result(ITEM_COOKED_CHICKEN), BLOCK_AIR);
    CHECK_EQ_INT(furnace_result(ITEM_RAW_MUTTON), ITEM_COOKED_MUTTON);
    CHECK_EQ_INT(furnace_result(ITEM_COOKED_MUTTON), BLOCK_AIR);
    CHECK_EQ_INT(furnace_result(ITEM_RAW_BEEF), ITEM_COOKED_BEEF);
    CHECK_EQ_INT(furnace_result(ITEM_COOKED_BEEF), BLOCK_AIR);
    CHECK_EQ_INT(furnace_result(ITEM_RAW_PORK), ITEM_COOKED_PORK);
    CHECK_EQ_INT(furnace_result(ITEM_COOKED_PORK), BLOCK_AIR); /* cooked once only */
    CHECK_EQ_INT(furnace_fuel_ms(ITEM_RAW_PORK), 0);
    CHECK_EQ_INT(over, 0);
    CHECK_EQ_INT(furnace_fuel_ms(BLOCK_PLANKS), 15000);
    CHECK_EQ_INT(furnace_fuel_ms(BLOCK_CRAFTING_TABLE), 15000);
    CHECK_EQ_INT(furnace_fuel_ms(BLOCK_CHEST), 15000);
    CHECK_EQ_INT(furnace_fuel_ms(ITEM_WOOD_PICKAXE), 10000);
    CHECK_EQ_INT(furnace_fuel_ms(ITEM_WOOD_AXE), 10000);
    CHECK_EQ_INT(furnace_fuel_ms(ITEM_WOOD_SHOVEL), 10000);
    CHECK_EQ_INT(furnace_fuel_ms(ITEM_STICK), 5000);
    CHECK_EQ_INT(furnace_fuel_ms(ITEM_CHARCOAL), 80000);
    CHECK_EQ_INT(furnace_fuel_ms(ITEM_STONE_PICKAXE), 0);
    /* fxi-: the rod and an enchanted wooden tool are not burnt (they are worth keeping). */
    CHECK_EQ_INT(furnace_fuel_ms(ITEM_FISHING_ROD), 0);
    CHECK_EQ_INT(ench_kind(ench_apply(ITEM_WOOD_PICKAXE, ENCH_EFFICIENCY, 1)), ENCH_EFFICIENCY);
    CHECK_EQ_INT(furnace_fuel_ms(ench_apply(ITEM_WOOD_PICKAXE, ENCH_EFFICIENCY, 1)), 0);
    CHECK_EQ_INT(furnace_fuel_ms(ench_apply(ITEM_TOOL_UP1, ENCH_UNBREAKING, 3)), 0);
    CHECK_EQ_INT(furnace_fuel_ms(ITEM_TOOL_UP1), 10000); /* a plain upgraded wooden one still is */
    CHECK_EQ_INT(furnace_fuel_ms(BLOCK_COBBLESTONE), 0);
    CHECK_EQ_INT(furnace_fuel_ms(BLOCK_FURNACE), 0);
    CHECK_EQ_INT(furnace_fuel_ms(BLOCK_AIR), 0);
    CHECK_EQ_INT(furnace_result(BLOCK_COBBLESTONE), BLOCK_STONE);
    CHECK_EQ_INT(furnace_result(BLOCK_STONE), BLOCK_SMOOTH_STONE); /* blk- */
    CHECK_EQ_INT(furnace_result(BLOCK_SMOOTH_STONE), BLOCK_AIR);
    CHECK_EQ_INT(furnace_result(BLOCK_PLANKS), BLOCK_AIR);
    CHECK_EQ_INT(furnace_result(BLOCK_AIR), BLOCK_AIR);
}

static void test_slot_ok(void)
{
    /* What is cooked: anything. */
    CHECK_EQ_INT(furnace_slot_ok(FURNACE_IN, BLOCK_AIR, 0, BLOCK_DIRT, 5), 1);
    CHECK_EQ_INT(furnace_slot_ok(FURNACE_IN, BLOCK_DIRT, 5, ITEM_APPLE, 1), 1);
    /* The fuel: only what burns, or nothing. */
    CHECK_EQ_INT(furnace_slot_ok(FURNACE_FUEL, BLOCK_AIR, 0, BLOCK_PLANKS, 3), 1);
    CHECK_EQ_INT(furnace_slot_ok(FURNACE_FUEL, BLOCK_PLANKS, 3, BLOCK_AIR, 0), 1);
    CHECK_EQ_INT(furnace_slot_ok(FURNACE_FUEL, BLOCK_AIR, 0, BLOCK_DIRT, 1), 0);
    CHECK_EQ_INT(furnace_slot_ok(FURNACE_FUEL, BLOCK_PLANKS, 3, BLOCK_COBBLESTONE, 3), 0);
    /* What came out: taken from, never put into. */
    CHECK_EQ_INT(furnace_slot_ok(FURNACE_OUT, BLOCK_STONE, 10, BLOCK_AIR, 0), 1);
    CHECK_EQ_INT(furnace_slot_ok(FURNACE_OUT, BLOCK_STONE, 10, BLOCK_STONE, 4), 1);
    CHECK_EQ_INT(furnace_slot_ok(FURNACE_OUT, BLOCK_STONE, 10, BLOCK_STONE, 10), 1);
    CHECK_EQ_INT(furnace_slot_ok(FURNACE_OUT, BLOCK_STONE, 10, BLOCK_STONE, 11), 0);
    CHECK_EQ_INT(furnace_slot_ok(FURNACE_OUT, BLOCK_STONE, 10, BLOCK_DIRT, 1), 0);
    CHECK_EQ_INT(furnace_slot_ok(FURNACE_OUT, BLOCK_AIR, 0, BLOCK_STONE, 1), 0);
    /* No other slot. */
    CHECK_EQ_INT(furnace_slot_ok(FURNACE_SLOTS, BLOCK_AIR, 0, BLOCK_AIR, 0), 1);
    CHECK_EQ_INT(furnace_slot_ok(FURNACE_SLOTS, BLOCK_AIR, 0, BLOCK_DIRT, 1), 0);
    CHECK_EQ_INT(furnace_slot_ok(-1, BLOCK_AIR, 0, BLOCK_DIRT, 1), 0);
}

static void test_cooking(void)
{
    Box b;

    /* Lit by the first plank, the cooking starts at once. */
    fill(&b, BLOCK_COBBLESTONE, 3, BLOCK_PLANKS, 2, BLOCK_AIR, 0);
    furnace_step(&b, 1000);
    CHECK_EQ_INT(b.burn == 15000 && b.burn_max == 15000 && b.cook == 1000, 1);
    CHECK_EQ_INT(has(&b, FURNACE_FUEL, BLOCK_PLANKS, 1), 1);
    /* One stone at 10 s, not before. */
    furnace_step(&b, 8999);
    CHECK_EQ_INT(b.cook == 9999 && b.block[FURNACE_OUT] == BLOCK_AIR, 1);
    CHECK_EQ_INT(b.burn, 15000 - 8999);
    furnace_step(&b, 1);
    CHECK_EQ_INT(b.cook, 0);
    CHECK_EQ_INT(has(&b, FURNACE_IN, BLOCK_COBBLESTONE, 2), 1);
    CHECK_EQ_INT(has(&b, FURNACE_OUT, BLOCK_STONE, 1), 1);
    /* The fire out, the second plank lights it with no gap. */
    furnace_step(&b, 6000);
    CHECK_EQ_INT(b.burn == 15000 && b.cook == 6000, 1);
    CHECK_EQ_INT(has(&b, FURNACE_FUEL, BLOCK_AIR, 0), 1);
    /* No fuel left: the fire goes out, the cooking goes back twice as
     * fast, never under 0. */
    fill(&b, BLOCK_COBBLESTONE, 1, BLOCK_AIR, 0, BLOCK_AIR, 0);
    b.burn = 1000;
    b.burn_max = 15000;
    b.cook = 5000;
    furnace_step(&b, 1000);
    CHECK_EQ_INT(b.burn == 0 && b.cook == 3000, 1);
    furnace_step(&b, 2000);
    CHECK_EQ_INT(b.cook, 0);
    CHECK_EQ_INT(has(&b, FURNACE_IN, BLOCK_COBBLESTONE, 1), 1);
    /* Burning with nothing it can cook: the fire burns down, the cooking
     * starts again from 0. */
    fill(&b, BLOCK_DIRT, 4, BLOCK_PLANKS, 5, BLOCK_AIR, 0);
    b.burn = 5000;
    b.burn_max = 15000;
    b.cook = 3000;
    furnace_step(&b, 1000);
    CHECK_EQ_INT(b.burn == 4000 && b.cook == 0, 1);
    /* Out, with nothing to cook (or nothing in): no fuel is lit. */
    fill(&b, BLOCK_DIRT, 4, BLOCK_PLANKS, 5, BLOCK_AIR, 0);
    furnace_step(&b, 1000);
    CHECK_EQ_INT(b.burn == 0 && has(&b, FURNACE_FUEL, BLOCK_PLANKS, 5), 1);
    fill(&b, BLOCK_AIR, 0, BLOCK_PLANKS, 5, BLOCK_AIR, 0);
    furnace_step(&b, 1000);
    CHECK_EQ_INT(b.burn == 0 && has(&b, FURNACE_FUEL, BLOCK_PLANKS, 5), 1);
    /* What came out full, or something else: nothing cooks, nothing lit. */
    fill(&b, BLOCK_COBBLESTONE, 5, BLOCK_PLANKS, 5, BLOCK_STONE, STACK_MAX);
    furnace_step(&b, 20000);
    CHECK_EQ_INT(b.burn == 0 && has(&b, FURNACE_FUEL, BLOCK_PLANKS, 5), 1);
    CHECK_EQ_INT(has(&b, FURNACE_IN, BLOCK_COBBLESTONE, 5), 1);
    fill(&b, BLOCK_COBBLESTONE, 5, BLOCK_PLANKS, 5, BLOCK_DIRT, 1);
    furnace_step(&b, 20000);
    CHECK_EQ_INT(b.burn == 0 && has(&b, FURNACE_OUT, BLOCK_DIRT, 1), 1);
    fill(&b, BLOCK_COBBLESTONE, 5, BLOCK_PLANKS, 5, BLOCK_STONE, STACK_MAX - 1);
    furnace_step(&b, 10000);
    CHECK_EQ_INT(has(&b, FURNACE_OUT, BLOCK_STONE, STACK_MAX), 1);
    /* A log: charcoal. The last one cooked leaves its slot empty. */
    fill(&b, BLOCK_LOG, 1, BLOCK_PLANKS, 5, BLOCK_AIR, 0);
    furnace_step(&b, 10000);
    CHECK_EQ_INT(has(&b, FURNACE_OUT, ITEM_CHARCOAL, 1), 1);
    CHECK_EQ_INT(has(&b, FURNACE_IN, BLOCK_AIR, 0), 1);
    /* A wooden tool burns whole, however many uses it had left; charcoal
     * burns longest. */
    fill(&b, BLOCK_COBBLESTONE, 5, ITEM_WOOD_PICKAXE, TOOL_WOOD_USES, BLOCK_AIR, 0);
    furnace_step(&b, 1);
    CHECK_EQ_INT(b.burn == 10000 && has(&b, FURNACE_FUEL, BLOCK_AIR, 0), 1);
    fill(&b, BLOCK_COBBLESTONE, 5, ITEM_CHARCOAL, 2, BLOCK_AIR, 0);
    furnace_step(&b, 1);
    CHECK_EQ_INT(b.burn_max == 80000 && has(&b, FURNACE_FUEL, ITEM_CHARCOAL, 1), 1);
    /* No time, or less: nothing at all. */
    fill(&b, BLOCK_COBBLESTONE, 5, BLOCK_PLANKS, 5, BLOCK_AIR, 0);
    furnace_step(&b, 0);
    furnace_step(&b, -500);
    CHECK_EQ_INT(b.burn == 0 && b.cook == 0 && has(&b, FURNACE_FUEL, BLOCK_PLANKS, 5), 1);
}

/* A minute's cooking as one long step, as seconds, and as 17 ms frames:
 * the same six stones, four planks burnt, whatever the frame rate. */
static void test_long_times(void)
{
    Box a, b, c;
    int i, same = 1;

    fill(&a, BLOCK_COBBLESTONE, STACK_MAX, BLOCK_PLANKS, STACK_MAX, BLOCK_AIR, 0);
    b = a;
    c = a;
    furnace_step(&a, 60000);
    for (i = 0; i < 60; i++)
        furnace_step(&b, 1000);
    same &= a.burn == b.burn && a.burn_max == b.burn_max && a.cook == b.cook;
    for (i = 0; i < FURNACE_SLOTS; i++)
        same &= a.block[i] == b.block[i] && a.count[i] == b.count[i];
    CHECK_EQ_INT(same, 1);
    CHECK_EQ_INT(has(&a, FURNACE_OUT, BLOCK_STONE, 6), 1);
    CHECK_EQ_INT(has(&a, FURNACE_IN, BLOCK_COBBLESTONE, STACK_MAX - 6), 1);
    CHECK_EQ_INT(has(&a, FURNACE_FUEL, BLOCK_PLANKS, STACK_MAX - 4), 1);
    CHECK_EQ_INT(a.burn == 1000 && a.cook == 0, 1);
    for (i = 0; i < 3529; i++) /* 59 993 ms: not yet the sixth */
        furnace_step(&c, 17);
    CHECK_EQ_INT(has(&c, FURNACE_OUT, BLOCK_STONE, 5), 1);
    furnace_step(&c, 17); /* 60 010 ms */
    CHECK_EQ_INT(has(&c, FURNACE_OUT, BLOCK_STONE, 6), 1);
    CHECK_EQ_INT(has(&c, FURNACE_FUEL, BLOCK_PLANKS, STACK_MAX - 4), 1);
}

/* Only a Box under a furnace block cooks: not a chest's, not one whose
 * block is gone. */
static void test_tick(void)
{
    Box *f, *ch, *gone;

    test_world_cleared(&s_w);
    world_set(&s_w, 2, 64, 3, BLOCK_FURNACE_WEST);
    world_set(&s_w, 5, 64, 5, BLOCK_CHEST);
    f = box_get(&s_w.boxes, 2, 64, 3);
    ch = box_get(&s_w.boxes, 5, 64, 5);
    gone = box_get(&s_w.boxes, -7, 64, 9);
    fill(f, BLOCK_COBBLESTONE, 2, BLOCK_PLANKS, 2, BLOCK_AIR, 0);
    *ch = *f;
    *gone = *f;
    f->x = 2, f->y = 64, f->z = 3;
    ch->x = 5, ch->y = 64, ch->z = 5;
    gone->x = -7, gone->y = 64, gone->z = 9;
    furnace_tick(&s_w, 10000);
    CHECK_EQ_INT(has(f, FURNACE_OUT, BLOCK_STONE, 1), 1);
    CHECK_EQ_INT(f->burn, 15000 - 9000);
    CHECK_EQ_INT(ch->burn == 0 && has(ch, FURNACE_FUEL, BLOCK_PLANKS, 2), 1);
    CHECK_EQ_INT(gone->burn == 0 && has(gone, FURNACE_FUEL, BLOCK_PLANKS, 2), 1);
    /* Any way round. */
    world_set(&s_w, -7, 64, 9, BLOCK_FURNACE_NORTH);
    furnace_tick(&s_w, 1000);
    CHECK_EQ_INT(gone->burn == 15000 && gone->cook == 1000, 1);
}

void test_furnace(void)
{
    test_tables();
    test_slot_ok();
    test_cooking();
    test_long_times();
    test_tick();
}
