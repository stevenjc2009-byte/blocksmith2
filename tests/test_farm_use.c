#include "block.h"
#include "chunk.h"
#include "farm.h"
#include "gamemode.h"
#include "hotbar.h"
#include "item.h"
#include "test.h"
#include "tool.h"
#include "use.h"
#include "world.h"

/* Row 6-03b: L with a hoe tills grass, snowy grass or dirt to farmland;
 * L with seeds on farmland plants wheat over it; only with air over the
 * block. A survival world wears the hoe one use and takes the seed. */

#define L 64 /* the height the scenes stand at */

static World s_w;
static const GameRules k_survival = { GAMEMODE_SURVIVAL, DEATH_NORMAL };
static const GameRules k_creative = { GAMEMODE_CREATIVE, DEATH_NORMAL };

static void farm_till(void)
{
    static const int soil[3] = { BLOCK_GRASS, BLOCK_SNOWY_GRASS, BLOCK_DIRT };
    int k;

    test_world_cleared(&s_w);
    for (k = 0; k < 3; k++) {
        world_set(&s_w, k, L, 0, soil[k]);
        CHECK_EQ_INT(farm_use(&s_w, ITEM_WOOD_HOE, k, L, 0), FARM_TILLED);
        CHECK_EQ_INT(world_get(&s_w, k, L, 0), BLOCK_FARMLAND);
        CHECK_EQ_INT(world_get(&s_w, k, L + 1, 0), BLOCK_AIR);
    }
    world_set(&s_w, 5, L, 0, BLOCK_GRASS);
    CHECK_EQ_INT(farm_use(&s_w, ITEM_STONE_HOE, 5, L, 0), FARM_TILLED);
    /* Farmland again, stone, sand: nothing. */
    CHECK_EQ_INT(farm_use(&s_w, ITEM_WOOD_HOE, 0, L, 0), FARM_NONE);
    world_set(&s_w, 6, L, 0, BLOCK_STONE);
    world_set(&s_w, 7, L, 0, BLOCK_SAND);
    CHECK_EQ_INT(farm_use(&s_w, ITEM_WOOD_HOE, 6, L, 0), FARM_NONE);
    CHECK_EQ_INT(farm_use(&s_w, ITEM_WOOD_HOE, 7, L, 0), FARM_NONE);
    CHECK_EQ_INT(world_get(&s_w, 6, L, 0) * 1000 + world_get(&s_w, 7, L, 0), BLOCK_STONE * 1000 + BLOCK_SAND);
    /* Not a hoe: a shovel, the hand, seeds, a block. */
    world_set(&s_w, 8, L, 0, BLOCK_GRASS);
    CHECK_EQ_INT(farm_use(&s_w, ITEM_WOOD_SHOVEL, 8, L, 0), FARM_NONE);
    CHECK_EQ_INT(farm_use(&s_w, BLOCK_AIR, 8, L, 0), FARM_NONE);
    CHECK_EQ_INT(farm_use(&s_w, ITEM_SEEDS, 8, L, 0), FARM_NONE);
    CHECK_EQ_INT(farm_use(&s_w, BLOCK_DIRT, 8, L, 0), FARM_NONE);
    CHECK_EQ_INT(world_get(&s_w, 8, L, 0), BLOCK_GRASS);
    /* Something over it, a plant even: nothing. */
    world_set(&s_w, 9, L, 0, BLOCK_GRASS);
    world_set(&s_w, 9, L + 1, 0, BLOCK_SHORT_GRASS);
    world_set(&s_w, 10, L, 0, BLOCK_DIRT);
    world_set(&s_w, 10, L + 1, 0, BLOCK_PLANKS);
    CHECK_EQ_INT(farm_use(&s_w, ITEM_WOOD_HOE, 9, L, 0), FARM_NONE);
    CHECK_EQ_INT(farm_use(&s_w, ITEM_WOOD_HOE, 10, L, 0), FARM_NONE);
    CHECK_EQ_INT(world_get(&s_w, 9, L, 0) * 1000 + world_get(&s_w, 10, L, 0), BLOCK_GRASS * 1000 + BLOCK_DIRT);
    /* The top of the world: no cell over it to plant in, so no tilling either. */
    world_set(&s_w, 11, WORLD_HEIGHT - 1, 0, BLOCK_GRASS);
    CHECK_EQ_INT(farm_use(&s_w, ITEM_WOOD_HOE, 11, WORLD_HEIGHT - 1, 0), FARM_NONE);
}

static void farm_plant(void)
{
    test_world_cleared(&s_w);
    world_set(&s_w, 0, L, 0, BLOCK_FARMLAND);
    CHECK_EQ_INT(farm_use(&s_w, ITEM_SEEDS, 0, L, 0), FARM_PLANTED);
    CHECK_EQ_INT(world_get(&s_w, 0, L + 1, 0), BLOCK_WHEAT);
    CHECK_EQ_INT(world_get(&s_w, 0, L, 0), BLOCK_FARMLAND);
    /* Planted already, and aimed at the wheat itself: nothing. */
    CHECK_EQ_INT(farm_use(&s_w, ITEM_SEEDS, 0, L, 0), FARM_NONE);
    CHECK_EQ_INT(farm_use(&s_w, ITEM_SEEDS, 0, L + 1, 0), FARM_NONE);
    CHECK_EQ_INT(world_get(&s_w, 0, L + 2, 0), BLOCK_AIR);
    /* Seeds on grass or dirt, wheat or bread on farmland: nothing. */
    world_set(&s_w, 1, L, 0, BLOCK_GRASS);
    world_set(&s_w, 2, L, 0, BLOCK_DIRT);
    world_set(&s_w, 3, L, 0, BLOCK_FARMLAND);
    CHECK_EQ_INT(farm_use(&s_w, ITEM_SEEDS, 1, L, 0), FARM_NONE);
    CHECK_EQ_INT(farm_use(&s_w, ITEM_SEEDS, 2, L, 0), FARM_NONE);
    CHECK_EQ_INT(farm_use(&s_w, ITEM_WHEAT, 3, L, 0), FARM_NONE);
    CHECK_EQ_INT(farm_use(&s_w, ITEM_BREAD, 3, L, 0), FARM_NONE);
    CHECK_EQ_INT(world_get(&s_w, 1, L + 1, 0) + world_get(&s_w, 2, L + 1, 0) + world_get(&s_w, 3, L + 1, 0), 0);
    /* A hoe on farmland with wheat on it: nothing (the wheat is over it). */
    CHECK_EQ_INT(farm_use(&s_w, ITEM_WOOD_HOE, 0, L, 0), FARM_NONE);
}

/* What it costs: a survival world a hoe's use or a seed; creative nothing;
 * nothing done, nothing taken. */
static void farm_cost(void)
{
    Hotbar hb;

    hotbar_init(&hb);
    test_world_cleared(&s_w);
    hb.chosen = 2;
    hb.block[2] = ITEM_WOOD_HOE;
    hb.count[2] = TOOL_WOOD_USES;
    world_set(&s_w, 0, L, 0, BLOCK_GRASS);
    CHECK_EQ_INT(use_farm(&s_w, &hb, &k_survival, 0, L, 0), FARM_TILLED);
    CHECK_EQ_INT(hb.count[2], TOOL_WOOD_USES - 1);
    CHECK_EQ_INT(use_farm(&s_w, &hb, &k_survival, 0, L, 0), FARM_NONE); /* farmland now */
    CHECK_EQ_INT(hb.count[2], TOOL_WOOD_USES - 1);
    world_set(&s_w, 1, L, 0, BLOCK_DIRT);
    CHECK_EQ_INT(use_farm(&s_w, &hb, &k_creative, 1, L, 0), FARM_TILLED);
    CHECK_EQ_INT(hb.count[2], TOOL_WOOD_USES - 1);

    hb.block[2] = ITEM_SEEDS;
    hb.count[2] = 2;
    CHECK_EQ_INT(use_farm(&s_w, &hb, &k_survival, 0, L, 0), FARM_PLANTED);
    CHECK_EQ_INT(hb.count[2], 1);
    CHECK_EQ_INT(use_farm(&s_w, &hb, &k_survival, 0, L, 0), FARM_NONE);
    CHECK_EQ_INT(hb.count[2], 1);
    CHECK_EQ_INT(use_farm(&s_w, &hb, &k_survival, 1, L, 0), FARM_PLANTED);
    CHECK_EQ_INT(hb.block[2] * 1000 + hb.count[2], BLOCK_AIR * 1000 + 0); /* the last seed gone */
    CHECK_EQ_INT(world_get(&s_w, 1, L + 1, 0), BLOCK_WHEAT);
}

void test_farm_use(void)
{
    farm_till();
    farm_plant();
    farm_cost();
}
