#include <string.h>

#include "achieve.h"
#include "bag.h"
#include "bed.h"
#include "block.h"
#include "box.h"
#include "craft.h"
#include "craft_list.h"
#include "farm.h"
#include "furnace.h"
#include "gamemode.h"
#include "hotbar.h"
#include "item.h"
#include "sign.h"
#include "survival.h"
#include "test.h"
#include "tool.h"
#include "use.h"
#include "world.h"

/* Row 7-07: where the game earns each achievement into the open world's
 * (achieve_live()): a log broken, a torch placed, seeds planted, the grid
 * and the list making a table, a pickaxe, a stone one or a furnace, a
 * furnace's cooking, a bed slept in at night, words on a sign; and none of
 * them in a creative world (off). */

#define L 64 /* the height the scenes stand at */

static const GameRules k_survival = { GAMEMODE_SURVIVAL, DEATH_NORMAL };

static World s_w;
static Dropped s_d;
static Signs s_signs;

static Achieve *live(void)
{
    return achieve_live();
}

/* The open world's, none earned, on (a survival world) or not. */
static void fresh(bool on)
{
    AchieveFrame f = { on, true, 0.2f, -1 };
    Stats st;

    stats_init(&st);
    achieve_init(live());
    achieve_step(live(), &st, &f, 0.0f); /* as the game turns it on or off */
}

static void hold(Hotbar *hb, int id, int n)
{
    hotbar_init(hb);
    hb->block[hb->chosen] = id;
    hb->count[hb->chosen] = n;
}

static void empty(Hotbar *hb, Bag *bag)
{
    int s;

    hotbar_init(hb);
    for (s = 0; s < HOTBAR_SLOTS; s++) {
        hb->block[s] = BLOCK_AIR;
        hb->count[s] = 0;
    }
    bag_init(bag);
}

static void test_use_hooks(void)
{
    Hotbar hb;

    fresh(true);
    dropped_init(&s_d);
    use_broke(&s_d, &k_survival, 1, 0, L, 0, BLOCK_STONE, BLOCK_AIR, BLOCK_AIR);
    CHECK_EQ_INT(achieve_count(live()), 0);
    use_broke(&s_d, &k_survival, 1, 0, L, 0, BLOCK_BIRCH_LOG, BLOCK_AIR, BLOCK_AIR);
    CHECK_EQ_INT(achieve_has(live(), ACHIEVE_WOOD) && achieve_count(live()) == 1, 1);

    fresh(true);
    hold(&hb, BLOCK_DIRT, 3);
    use_placed(&hb, &k_survival);
    CHECK_EQ_INT(achieve_count(live()), 0);
    hold(&hb, BLOCK_TORCH, 3);
    use_placed(&hb, &k_survival);
    CHECK_EQ_INT(achieve_has(live(), ACHIEVE_TORCH) && achieve_count(live()) == 1, 1);
    CHECK_EQ_INT(hb.count[hb.chosen], 2); /* still placed as before */

    fresh(true);
    test_world_cleared(&s_w);
    world_set(&s_w, 0, L, 0, BLOCK_GRASS);
    hold(&hb, ITEM_WOOD_HOE, TOOL_WOOD_USES);
    CHECK_EQ_INT(use_farm(&s_w, &hb, &k_survival, 0, L, 0), FARM_TILLED);
    CHECK_EQ_INT(achieve_count(live()), 0); /* tilling is not planting */
    hold(&hb, ITEM_SEEDS, 2);
    CHECK_EQ_INT(use_farm(&s_w, &hb, &k_survival, 0, L, 0), FARM_PLANTED);
    CHECK_EQ_INT(achieve_has(live(), ACHIEVE_PLANT) && achieve_count(live()) == 1, 1);
}

static void test_crafting(void)
{
    static const Recipe furnace = { 1, 1, { BLOCK_SAND }, BLOCK_FURNACE, 1 };
    static const Recipe stone_pick = { 1, 1, { BLOCK_GRAVEL }, ITEM_STONE_PICKAXE,
                                       TOOL_STONE_USES };
    Craft c;
    Hotbar hb;
    Bag bag;

    /* The grid: four planks make the crafting table; a log's planks earn
     * nothing. */
    fresh(true);
    empty(&hb, &bag);
    craft_init(&c);
    craft_press(&c, &hb, &bag, CRAFT_TAB_X + CRAFT_TAB_W / 2, CRAFT_TAB_Y + CRAFT_TAB_H / 2);
    c.cell[4] = BLOCK_SPRUCE_LOG;
    c.count[4] = 1;
    CHECK_EQ_INT(craft_make(&c, &hb, &bag), 1);
    CHECK_EQ_INT(achieve_count(live()), 0);
    c.cell[0] = c.cell[1] = c.cell[3] = c.cell[4] = BLOCK_PLANKS;
    c.count[0] = c.count[1] = c.count[3] = c.count[4] = 1;
    CHECK_EQ_INT(craft_make(&c, &hb, &bag), 1);
    CHECK_EQ_INT(achieve_has(live(), ACHIEVE_TABLE) && achieve_count(live()) == 1, 1);
    /* The list: a furnace, then a stone pickaxe (a pickaxe too). */
    empty(&hb, &bag);
    bag.block[0] = BLOCK_SAND;
    bag.count[0] = 1;
    bag.block[1] = BLOCK_GRAVEL;
    bag.count[1] = 1;
    CHECK_EQ_INT(craft_list_make(&furnace, &hb, &bag), 1);
    CHECK_EQ_INT(achieve_has(live(), ACHIEVE_FURNACE) && achieve_count(live()) == 2, 1);
    CHECK_EQ_INT(craft_list_make(&stone_pick, &hb, &bag), 1);
    CHECK_EQ_INT(achieve_has(live(), ACHIEVE_PICKAXE) && achieve_has(live(), ACHIEVE_STONE_PICK),
                 1);
    CHECK_EQ_INT(achieve_count(live()), 4);
    /* Nothing made: nothing earned. */
    fresh(true);
    empty(&hb, &bag);
    CHECK_EQ_INT(craft_list_make(&furnace, &hb, &bag), 0);
    CHECK_EQ_INT(achieve_count(live()), 0);
}

static void test_furnace_bed_sign(void)
{
    Box b;
    Survival s;
    float t;
    int k;

    /* A furnace's first thing cooked, not before. */
    fresh(true);
    memset(&b, 0, sizeof b);
    b.block[FURNACE_IN] = BLOCK_COBBLESTONE;
    b.count[FURNACE_IN] = 2;
    b.block[FURNACE_FUEL] = BLOCK_PLANKS;
    b.count[FURNACE_FUEL] = 1;
    for (k = 0; k < 9; k++)
        furnace_step(&b, FURNACE_COOK_MS / 10);
    CHECK_EQ_INT(achieve_count(live()), 0);
    furnace_step(&b, FURNACE_COOK_MS / 10);
    CHECK_EQ_INT(b.block[FURNACE_OUT] == BLOCK_STONE && b.count[FURNACE_OUT] == 1, 1);
    CHECK_EQ_INT(achieve_has(live(), ACHIEVE_COOK) && achieve_count(live()) == 1, 1);

    /* A bed by day only sets the spawn; at night it sleeps. */
    fresh(true);
    survival_init(&s, (float)L);
    t = 0.2f;
    CHECK_EQ_INT(bed_use(&s, &t, 0, L, 0), 0);
    CHECK_EQ_INT(achieve_count(live()), 0);
    t = 0.7f;
    CHECK_EQ_INT(bed_use(&s, &t, 0, L, 0), 1);
    CHECK_EQ_INT(achieve_has(live(), ACHIEVE_SLEEP) && achieve_count(live()) == 1, 1);

    /* Words on a sign; a blank one is no writing. */
    fresh(true);
    sign_init(&s_signs);
    CHECK_EQ_INT(sign_write(&s_signs, 0, L, 0, "   "), 1);
    CHECK_EQ_INT(achieve_count(live()), 0);
    CHECK_EQ_INT(sign_write(&s_signs, 0, L, 0, "HELLO"), 1);
    CHECK_EQ_INT(achieve_has(live(), ACHIEVE_SIGN) && achieve_count(live()) == 1, 1);
}

/* A creative world: every one of the hooks above earns nothing. */
static void test_creative(void)
{
    static const Recipe table = { 1, 1, { BLOCK_SAND }, BLOCK_CRAFTING_TABLE, 1 };
    Hotbar hb;
    Bag bag;
    Box b;
    Survival s;
    float t = 0.7f;
    int k;

    fresh(false);
    CHECK_EQ_INT(live()->on, 0);
    use_broke(&s_d, &k_survival, 1, 0, L, 0, BLOCK_LOG, BLOCK_AIR, BLOCK_AIR);
    hold(&hb, BLOCK_TORCH, 3);
    use_placed(&hb, &k_survival);
    test_world_cleared(&s_w);
    world_set(&s_w, 0, L, 0, BLOCK_FARMLAND);
    hold(&hb, ITEM_SEEDS, 2);
    CHECK_EQ_INT(use_farm(&s_w, &hb, &k_survival, 0, L, 0), FARM_PLANTED);
    empty(&hb, &bag);
    bag.block[0] = BLOCK_SAND;
    bag.count[0] = 1;
    CHECK_EQ_INT(craft_list_make(&table, &hb, &bag), 1);
    memset(&b, 0, sizeof b);
    b.block[FURNACE_IN] = BLOCK_COBBLESTONE;
    b.count[FURNACE_IN] = 1;
    b.block[FURNACE_FUEL] = BLOCK_PLANKS;
    b.count[FURNACE_FUEL] = 1;
    for (k = 0; k < 10; k++)
        furnace_step(&b, FURNACE_COOK_MS / 10);
    survival_init(&s, (float)L);
    CHECK_EQ_INT(bed_use(&s, &t, 0, L, 0), 1);
    sign_init(&s_signs);
    CHECK_EQ_INT(sign_write(&s_signs, 0, L, 0, "HELLO"), 1);
    CHECK_EQ_INT(achieve_count(live()), 0);
    CHECK_EQ_INT((int)live()->waiting, 0);
}

void test_achieve_hooks(void)
{
    test_use_hooks();
    test_crafting();
    test_furnace_bed_sign();
    test_creative();
    achieve_init(live()); /* off again for the tests after */
    stats_init(stats_live());
}
