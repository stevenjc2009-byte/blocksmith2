#include <stdint.h>
#include <string.h>

#include "block.h"
#include "blocktex.h"
#include "furnace.h"
#include "item.h"
#include "mine.h"
#include "recipe.h"
#include "test.h"
#include "tool.h"

/* cav- group: the four ores (ores.h puts them in the ground) and what they
 * give: what each drops, which pickaxe it wants, how long it takes,
 * smelting, and the iron pickaxe and coal's torches made from them. Where
 * they lie is test_caves.c's. */

/* The recipe making out (one of n), or 0 (NULL). */
static const Recipe *making(int out)
{
    int i;

    for (i = 0; i < recipe_count(); i++)
        if (recipe_at(i)->out == out)
            return recipe_at(i);
    return 0;
}

static void test_ore_drops(void)
{
    CHECK_EQ_INT(item_drop_of(BLOCK_COAL_ORE), ITEM_COAL);
    CHECK_EQ_INT(item_drop_of(BLOCK_DIAMOND_ORE), ITEM_DIAMOND);
    CHECK_EQ_INT(item_drop_of(BLOCK_IRON_ORE), BLOCK_IRON_ORE); /* to smelt */
    CHECK_EQ_INT(item_drop_of(BLOCK_GOLD_ORE), BLOCK_GOLD_ORE);
    CHECK_EQ_INT(item_drop_of(BLOCK_LAVA), BLOCK_AIR);
    CHECK_EQ_INT(item_is(ITEM_COAL) && item_is(ITEM_IRON_INGOT) && item_is(ITEM_GOLD_INGOT) &&
                 item_is(ITEM_DIAMOND) && item_is(ITEM_IRON_PICKAXE), 1);
    CHECK_EQ_INT(block_solid(BLOCK_COAL_ORE) && block_opaque(BLOCK_DIAMOND_ORE), 1);
}

/* Which pickaxe each ore wants: a wood one any coal, stone iron, iron gold and diamond. */
static void test_ore_tiers(void)
{
    static const int k_ore[4] = { BLOCK_COAL_ORE, BLOCK_IRON_ORE, BLOCK_GOLD_ORE, BLOCK_DIAMOND_ORE };
    static const int k_need[4] = { 1, 2, 3, 3 };
    int i;

    CHECK_EQ_INT(tool_tier(ITEM_WOOD_PICKAXE), 1);
    CHECK_EQ_INT(tool_tier(ITEM_STONE_PICKAXE), 2);
    CHECK_EQ_INT(tool_tier(ITEM_IRON_PICKAXE), 3);
    CHECK_EQ_INT(tool_tier(ITEM_STONE_AXE), 0);
    for (i = 0; i < 4; i++) {
        int b = k_ore[i];

        CHECK_EQ_INT(tool_wants(b), TOOL_PICKAXE);
        CHECK_EQ_INT(tool_needed(b), 1);
        CHECK_EQ_INT(tool_tier_needed(b), k_need[i]);
        CHECK_EQ_INT(tool_harvests(b, BLOCK_AIR), 0); /* by hand: nothing */
        CHECK_EQ_INT(tool_harvests(b, ITEM_WOOD_PICKAXE), k_need[i] <= 1);
        CHECK_EQ_INT(tool_harvests(b, ITEM_STONE_PICKAXE), k_need[i] <= 2);
        CHECK_EQ_INT(tool_harvests(b, ITEM_IRON_PICKAXE), 1);
        CHECK_EQ_INT(mine_time(b) == 4.5f, 1); /* Minecraft's 3, by the 1.5 the others take */
        CHECK_EQ_INT(mine_time_with(b, ITEM_IRON_PICKAXE) == 4.5f / TOOL_IRON_SPEED, 1);
        /* too weak a pickaxe digs as slowly as a hand */
        CHECK_EQ_INT(mine_time_with(b, ITEM_WOOD_PICKAXE) ==
                         (k_need[i] <= 1 ? 4.5f / (float)tool_speed(ITEM_WOOD_PICKAXE)
                                         : 4.5f / (float)tool_speed(ITEM_WOOD_PICKAXE) * 10.0f / 3.0f), 1);
    }
    CHECK_EQ_INT(tool_kind(ITEM_IRON_PICKAXE), TOOL_PICKAXE);
    CHECK_EQ_INT(tool_uses(ITEM_IRON_PICKAXE), TOOL_IRON_USES);
    CHECK_EQ_INT(tool_speed(ITEM_IRON_PICKAXE) > tool_speed(ITEM_STONE_PICKAXE), 1);
    CHECK_EQ_INT(tool_upgrade(ITEM_IRON_PICKAXE), BLOCK_AIR); /* no upgrades */
    CHECK_EQ_INT(mine_time(BLOCK_LAVA) < 0.0f, 1); /* never dug */
}

static void test_ore_smelt(void)
{
    CHECK_EQ_INT(furnace_result(BLOCK_IRON_ORE), ITEM_IRON_INGOT);
    CHECK_EQ_INT(furnace_result(BLOCK_GOLD_ORE), ITEM_GOLD_INGOT);
    CHECK_EQ_INT(furnace_result(BLOCK_COAL_ORE), BLOCK_AIR);
    CHECK_EQ_INT(furnace_result(BLOCK_DIAMOND_ORE), BLOCK_AIR);
    CHECK_EQ_INT(furnace_result(ITEM_IRON_INGOT), BLOCK_AIR);
    CHECK_EQ_INT(furnace_fuel_ms(ITEM_COAL), furnace_fuel_ms(ITEM_CHARCOAL)); /* coal burns as charcoal */
    CHECK_EQ_INT(furnace_fuel_ms(BLOCK_COAL_ORE), 0);
    CHECK_EQ_INT(furnace_fuel_ms(ITEM_DIAMOND), 0);
}

static void test_ore_recipes(void)
{
    const Recipe *pick = making(ITEM_IRON_PICKAXE);
    int grid[CRAFT_CELLS], i, torches = 0;

    CHECK_EQ_INT(pick != 0, 1);
    memset(grid, 0, sizeof grid);
    grid[0] = grid[1] = grid[2] = ITEM_IRON_INGOT; /* three ingots over two sticks */
    grid[4] = grid[7] = ITEM_STICK;
    CHECK_EQ_INT(recipe_match(grid) == pick, 1);
    grid[1] = ITEM_GOLD_INGOT;
    CHECK_EQ_INT(recipe_match(grid) == pick, 0);
    memset(grid, 0, sizeof grid);
    grid[0] = ITEM_COAL; /* coal on a stick: four torches */
    grid[3] = ITEM_STICK;
    CHECK_EQ_INT(recipe_match(grid) != 0 && recipe_match(grid)->out == BLOCK_TORCH && recipe_match(grid)->n == 4, 1);
    for (i = 0; i < recipe_count(); i++)
        torches += recipe_at(i)->out == BLOCK_TORCH;
    CHECK_EQ_INT(torches, 2); /* charcoal's and coal's */
    /* no recipe makes them from other things; v0.4.0 (BLK-16): a metal block undone is the one way */
    CHECK_EQ_INT(making(ITEM_GOLD_INGOT) == 0 || (making(ITEM_GOLD_INGOT)->w == 1 && making(ITEM_GOLD_INGOT)->cell[0] == BLOCK_GOLD_BLOCK), 1);
    CHECK_EQ_INT(making(ITEM_DIAMOND) == 0 || (making(ITEM_DIAMOND)->w == 1 && making(ITEM_DIAMOND)->cell[0] == BLOCK_DIAMOND_BLOCK), 1);
    CHECK_EQ_INT(making(BLOCK_LAVA) == 0, 1);
}

/* Each ore its own tile on every face, lava its own; each item its own picture. */
static void test_ore_tiles(void)
{
    static const int k_block[5] = { BLOCK_COAL_ORE, BLOCK_IRON_ORE, BLOCK_GOLD_ORE, BLOCK_DIAMOND_ORE, BLOCK_LAVA };
    static const int k_tile[5] = { TILE_COAL_ORE, TILE_IRON_ORE, TILE_GOLD_ORE, TILE_DIAMOND_ORE, TILE_LAVA };
    static const int k_item[5] = { ITEM_COAL, ITEM_IRON_INGOT, ITEM_GOLD_INGOT, ITEM_DIAMOND, ITEM_IRON_PICKAXE };
    static const int k_item_tile[5] = { TILE_COAL, TILE_IRON_INGOT, TILE_GOLD_INGOT, TILE_DIAMOND, TILE_IRON_PICKAXE };
    int i, f;

    for (i = 0; i < 5; i++) {
        for (f = 0; f < FACE_COUNT; f++)
            CHECK_EQ_INT(block_face_tile(k_block[i], f), k_tile[i]);
        CHECK_EQ_INT(item_tile(k_item[i]), k_item_tile[i]);
        CHECK_EQ_INT(k_tile[i] < 206 && k_item_tile[i] < 206, 1); /* clear of the sun and moon's tiles */
    }
}

void test_ores(void)
{
    test_ore_drops();
    test_ore_tiers();
    test_ore_smelt();
    test_ore_recipes();
    test_ore_tiles();
}
