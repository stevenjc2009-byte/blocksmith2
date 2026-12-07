#include <stdint.h>

#include "bag.h"
#include "block.h"
#include "dropped.h"
#include "hotbar.h"
#include "item.h"
#include "mech.h"
#include "test.h"
#include "use.h"

/* Rows 5-04 and 5-05: what R breaking a block drops (an apple from leaves
 * too), eating and placing using one up, and what dying drops and RESPAWN
 * keeps under each death rule. */

static const GameRules k_survival = { GAMEMODE_SURVIVAL, DEATH_NORMAL };
static const GameRules k_keep = { GAMEMODE_SURVIVAL, DEATH_KEEP_ITEMS };
static const GameRules k_one = { GAMEMODE_SURVIVAL, DEATH_ONE_CHANCE };
static const GameRules k_creative = { GAMEMODE_CREATIVE, DEATH_NORMAL };

#define HAND BLOCK_AIR /* nothing in the hand (row 5-08: tools, test_tool.c) */

/* The first oak leaf place along x at y 64, z 0 that drops an apple with
 * this seed, and the first that does not. */
static int dropping(uint32_t seed, int want)
{
    int x;

    for (x = 0; x < 1000; x++)
        if (item_apple_drops(seed, x, 64, 0, BLOCK_OAK_LEAVES) == want)
            return x;
    return -1;
}

/* How many of id the drops hold between them. */
static int held_of(const Dropped *d, int id)
{
    int k, n = 0;

    for (k = 0; k < DROPPED_MAX; k++)
        if (d->d[k].live && d->d[k].id == id)
            n += d->d[k].count;
    return n;
}

static void test_broke(void)
{
    Dropped d;
    int yes = dropping(5u, 1), no = dropping(5u, 0), k;

    CHECK_EQ_INT(yes >= 0 && no >= 0, 1);
    dropped_init(&d);
    /* Leaves with no apple: nothing. */
    CHECK_EQ_INT(use_broke(&d, &k_survival, 5u, no, 64, 0, BLOCK_OAK_LEAVES, BLOCK_AIR, HAND), 0);
    CHECK_EQ_INT(dropped_live(&d), 0);
    /* Leaves with one: an apple, from the block's middle. */
    CHECK_EQ_INT(use_broke(&d, &k_survival, 5u, yes, 64, 0, BLOCK_OAK_LEAVES, BLOCK_AIR, HAND), 1);
    CHECK_EQ_INT(held_of(&d, ITEM_APPLE), 1);
    CHECK_EQ_INT(dropped_live(&d), 1);
    for (k = 0; k < DROPPED_MAX; k++)
        if (d.d[k].live) {
            CHECK_EQ_INT(d.d[k].x == (float)yes + 0.5f && d.d[k].z == 0.5f, 1);
            CHECK_EQ_INT(d.d[k].y == 64.5f - DROPPED_SIZE * 0.5f, 1);
        }
    /* Stone drops cobblestone (with a pickaxe), grass dirt, a log itself. */
    dropped_init(&d);
    CHECK_EQ_INT(use_broke(&d, &k_survival, 5u, 3, 64, 0, BLOCK_STONE, BLOCK_AIR, ITEM_WOOD_PICKAXE), 1);
    CHECK_EQ_INT(held_of(&d, BLOCK_COBBLESTONE), 1);
    CHECK_EQ_INT(held_of(&d, BLOCK_STONE), 0);
    CHECK_EQ_INT(use_broke(&d, &k_survival, 5u, 9, 64, 0, BLOCK_GRASS, BLOCK_AIR, HAND), 1);
    CHECK_EQ_INT(held_of(&d, BLOCK_DIRT), 1);
    CHECK_EQ_INT(use_broke(&d, &k_keep, 5u, 15, 64, 0, BLOCK_LOG, BLOCK_AIR, HAND), 1);
    CHECK_EQ_INT(held_of(&d, BLOCK_LOG), 1);
    /* What stood on it drops too, from the cell over it: a torch itself,
     * short grass nothing. */
    dropped_init(&d);
    CHECK_EQ_INT(use_broke(&d, &k_survival, 5u, 3, 64, 0, BLOCK_DIRT, BLOCK_TORCH, HAND), 2);
    CHECK_EQ_INT(held_of(&d, BLOCK_DIRT) == 1 && held_of(&d, BLOCK_TORCH) == 1, 1);
    for (k = 0; k < DROPPED_MAX; k++)
        if (d.d[k].live && d.d[k].id == BLOCK_TORCH)
            CHECK_EQ_INT(d.d[k].y == 65.5f - DROPPED_SIZE * 0.5f, 1);
    dropped_init(&d);
    CHECK_EQ_INT(use_broke(&d, &k_survival, 5u, 3, 64, 0, BLOCK_DIRT, BLOCK_SHORT_GRASS, HAND), 1);
    CHECK_EQ_INT(dropped_live(&d) == 1 && held_of(&d, BLOCK_DIRT) == 1, 1);
    /* Nothing broke: nothing. */
    dropped_init(&d);
    CHECK_EQ_INT(use_broke(&d, &k_survival, 5u, yes, 64, 0, BLOCK_AIR, BLOCK_TORCH, HAND), 0);
    CHECK_EQ_INT(dropped_live(&d), 0);
    /* Creative: never anything. */
    CHECK_EQ_INT(use_broke(&d, &k_creative, 5u, yes, 64, 0, BLOCK_OAK_LEAVES, BLOCK_AIR, HAND), 0);
    CHECK_EQ_INT(use_broke(&d, &k_creative, 5u, 3, 64, 0, BLOCK_STONE, BLOCK_TORCH, HAND), 0);
    CHECK_EQ_INT(dropped_live(&d), 0);
}

static void test_food(void)
{
    Hotbar hb;
    Survival s;

    mech_init(mech_live()); /* MECH-13: nothing eaten yet */
    hotbar_init(&hb);
    survival_init(&s, 64.0f);
    /* A block, or nothing: not food, L places. */
    CHECK_EQ_INT(use_food(&hb, &s, &k_survival), 0);
    hb.chosen = 7;
    CHECK_EQ_INT(use_food(&hb, &s, &k_survival), 0);
    /* Two apples, full: not eaten, but L places nothing. */
    hb.block[7] = ITEM_APPLE;
    hb.count[7] = 2;
    CHECK_EQ_INT(use_food(&hb, &s, &k_survival), 1);
    CHECK_EQ_INT(hb.block[7] == ITEM_APPLE && hb.count[7] == 2, 1);
    CHECK_EQ_INT(s.food, 20);
    /* Hungry: one eaten, one left. */
    s.food = 11;
    CHECK_EQ_INT(use_food(&hb, &s, &k_survival), 1);
    CHECK_EQ_INT(hb.block[7] == ITEM_APPLE && hb.count[7] == 1, 1);
    CHECK_EQ_INT(s.food, 15);
    /* The last: the slot empty. */
    CHECK_EQ_INT(use_food(&hb, &s, &k_survival), 1);
    CHECK_EQ_INT(hb.block[7] == BLOCK_AIR && hb.count[7] == 0, 1);
    CHECK_EQ_INT(s.food, 18); /* MECH-13: the same food again in a row: 4 less 1 */
    /* Only the chosen slot's. */
    s.food = 15;
    hb.block[2] = ITEM_APPLE;
    hb.count[2] = 1;
    CHECK_EQ_INT(use_food(&hb, &s, &k_survival), 0);
    CHECK_EQ_INT(hb.block[2] == ITEM_APPLE && s.food == 15, 1);
    /* Creative or dead: not eaten. */
    hb.chosen = 2;
    CHECK_EQ_INT(use_food(&hb, &s, &k_creative), 1);
    CHECK_EQ_INT(hb.block[2] == ITEM_APPLE && hb.count[2] == 1 && s.food == 15, 1);
    s.health = 0;
    CHECK_EQ_INT(use_food(&hb, &s, &k_survival), 1);
    CHECK_EQ_INT(hb.block[2] == ITEM_APPLE && hb.count[2] == 1 && s.food == 15, 1);
}

static void test_placed(void)
{
    Hotbar hb;

    hotbar_init(&hb);
    hb.chosen = 1;
    hb.count[1] = 3;
    use_placed(&hb, &k_survival);
    CHECK_EQ_INT(hb.block[1] == BLOCK_DIRT && hb.count[1] == 2, 1);
    use_placed(&hb, &k_keep);
    use_placed(&hb, &k_survival);
    CHECK_EQ_INT(hb.block[1] == BLOCK_AIR && hb.count[1] == 0, 1); /* the last one */
    use_placed(&hb, &k_survival); /* an empty slot stays empty */
    CHECK_EQ_INT(hb.block[1] == BLOCK_AIR && hb.count[1] == 0, 1);
    /* Creative never runs out. */
    hb.chosen = 2;
    use_placed(&hb, &k_creative);
    use_placed(&hb, &k_creative);
    CHECK_EQ_INT(hb.block[2] == BLOCK_STONE && hb.count[2] == 1, 1);
    CHECK_EQ_INT(hb.block[0] == BLOCK_GRASS && hb.count[0] == 1, 1); /* others untouched */
}

static void test_spill(void)
{
    Dropped d;
    Hotbar hb;
    Bag bag;
    int k;

    hotbar_init(&hb);
    hb.count[2] = 40; /* stone */
    bag_init(&bag);
    bag.block[3] = BLOCK_LOG;
    bag.count[3] = 64;
    bag.block[9] = ITEM_APPLE;
    bag.count[9] = 5;
    /* NORMAL: every stack drops where the player died, nothing else. */
    dropped_init(&d);
    use_spill(&d, &hb, &bag, &k_survival, 10.5f, 70.0f, -3.5f);
    CHECK_EQ_INT(held_of(&d, BLOCK_GRASS) == 1 && held_of(&d, BLOCK_DIRT) == 1, 1);
    CHECK_EQ_INT(held_of(&d, BLOCK_STONE) == 40 && held_of(&d, BLOCK_TORCH) == 1, 1);
    CHECK_EQ_INT(held_of(&d, BLOCK_SAND) == 1 && held_of(&d, BLOCK_LOG) == 64, 1);
    CHECK_EQ_INT(held_of(&d, ITEM_APPLE), 5);
    CHECK_EQ_INT(dropped_live(&d), 7);
    for (k = 0; k < DROPPED_MAX; k++)
        if (d.d[k].live)
            CHECK_EQ_INT(d.d[k].x == 10.5f && d.d[k].y == 70.0f && d.d[k].z == -3.5f, 1);
    /* It only drops: the slots stay until use_respawn(). */
    CHECK_EQ_INT(hb.block[2] == BLOCK_STONE && hb.count[2] == 40 && bag.block[3] == BLOCK_LOG, 1);
    /* KEEP ITEMS, ONE CHANCE, creative: nothing. */
    dropped_init(&d);
    use_spill(&d, &hb, &bag, &k_keep, 10.5f, 70.0f, -3.5f);
    use_spill(&d, &hb, &bag, &k_one, 10.5f, 70.0f, -3.5f);
    use_spill(&d, &hb, &bag, &k_creative, 10.5f, 70.0f, -3.5f);
    CHECK_EQ_INT(dropped_live(&d), 0);
}

/* Row 5-06: dying with the crafting grid holding things. */
static void test_grid_death(void)
{
    Dropped d;
    Hotbar hb;
    Bag bag;
    Craft c;
    int s;

    /* Given back to the slots (use_spill() then drops them with the rest). */
    hotbar_init(&hb);
    bag_init(&bag);
    craft_init(&c);
    c.open = true;
    c.cell[0] = BLOCK_LOG;
    c.count[0] = 3;
    dropped_init(&d);
    use_grid_death(&d, &c, &hb, &bag, &k_survival, 1.5f, 70.0f, 2.5f);
    CHECK_EQ_INT(c.open, 0);
    CHECK_EQ_INT(c.cell[0] == BLOCK_AIR && c.count[0] == 0, 1);
    CHECK_EQ_INT(hb.block[5] == BLOCK_LOG && hb.count[5] == 3, 1);
    CHECK_EQ_INT(dropped_live(&d), 0);
    /* No room: NORMAL drops them from the grid where the player died. */
    for (s = 0; s < HOTBAR_SLOTS; s++) {
        hb.block[s] = BLOCK_STONE;
        hb.count[s] = STACK_MAX;
    }
    for (s = 0; s < BAG_SLOTS; s++) {
        bag.block[s] = BLOCK_STONE;
        bag.count[s] = STACK_MAX;
    }
    c.cell[4] = ITEM_APPLE;
    c.count[4] = 2;
    use_grid_death(&d, &c, &hb, &bag, &k_survival, 1.5f, 70.0f, 2.5f);
    CHECK_EQ_INT(held_of(&d, ITEM_APPLE), 2);
    CHECK_EQ_INT(dropped_live(&d), 1);
    for (s = 0; s < DROPPED_MAX; s++)
        if (d.d[s].live)
            CHECK_EQ_INT(d.d[s].x == 1.5f && d.d[s].y == 70.0f && d.d[s].z == 2.5f, 1);
    CHECK_EQ_INT(c.cell[4] == BLOCK_AIR && c.count[4] == 0, 1);
    /* KEEP ITEMS, ONE CHANCE, creative: no drops; they stay in the grid. */
    dropped_init(&d);
    c.cell[4] = ITEM_APPLE;
    c.count[4] = 2;
    use_grid_death(&d, &c, &hb, &bag, &k_keep, 1.5f, 70.0f, 2.5f);
    use_grid_death(&d, &c, &hb, &bag, &k_one, 1.5f, 70.0f, 2.5f);
    use_grid_death(&d, &c, &hb, &bag, &k_creative, 1.5f, 70.0f, 2.5f);
    CHECK_EQ_INT(dropped_live(&d), 0);
    CHECK_EQ_INT(c.cell[4] == ITEM_APPLE && c.count[4] == 2, 1);
}

static void test_new_world(void)
{
    Hotbar hb;
    Bag bag;
    int s;

    hotbar_init(&hb);
    bag_init(&bag);
    use_new_world(&hb, &bag, &k_creative); /* creative keeps the starting blocks */
    CHECK_EQ_INT(hb.block[0] == BLOCK_GRASS && hb.block[4] == BLOCK_SAND, 1);
    bag.block[5] = BLOCK_LOG;
    bag.count[5] = 3;
    use_new_world(&hb, &bag, &k_keep); /* survival starts empty-handed */
    for (s = 0; s < HOTBAR_SLOTS; s++)
        CHECK_EQ_INT(hb.block[s] == BLOCK_AIR && hb.count[s] == 0, 1);
    for (s = 0; s < BAG_SLOTS; s++)
        CHECK_EQ_INT(bag.block[s] == BLOCK_AIR && bag.count[s] == 0, 1);
}

static void test_respawn(void)
{
    Hotbar hb;
    Bag bag;
    Survival s;

    /* NORMAL: everything gone. */
    hotbar_init(&hb);
    bag_init(&bag);
    bag.block[3] = BLOCK_LOG;
    bag.count[3] = 9;
    survival_init(&s, 64.0f);
    s.health = 0;
    s.food = 2;
    use_respawn(&hb, &bag, &s, &k_survival, 72.0f);
    CHECK_EQ_INT(hb.block[0] == BLOCK_AIR && hb.block[4] == BLOCK_AIR && bag.block[3] == BLOCK_AIR, 1);
    CHECK_EQ_INT(hb.count[0] == 0 && bag.count[3] == 0, 1);
    CHECK_EQ_INT(s.health == 20 && s.food == 20 && s.top == 72.0f, 1);
    /* KEEP ITEMS: all kept. */
    hotbar_init(&hb);
    bag.block[3] = BLOCK_LOG;
    bag.count[3] = 9;
    s.health = 0;
    use_respawn(&hb, &bag, &s, &k_keep, 72.0f);
    CHECK_EQ_INT(hb.block[0] == BLOCK_GRASS && hb.block[4] == BLOCK_SAND && bag.block[3] == BLOCK_LOG, 1);
    CHECK_EQ_INT(bag.count[3], 9);
    CHECK_EQ_INT(s.health, 20);
}

void test_use(void)
{
    test_broke();
    test_food();
    test_placed();
    test_spill();
    test_grid_death();
    test_new_world();
    test_respawn();
}
