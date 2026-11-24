#include <stdint.h>

#include "bag.h"
#include "block.h"
#include "hotbar.h"
#include "item.h"
#include "test.h"
#include "use.h"

/* Row 5-04: an apple from the leaves R breaks, eating with L, and what
 * RESPAWN keeps under each death rule. */

static const GameRules k_survival = { GAMEMODE_SURVIVAL, DEATH_NORMAL };
static const GameRules k_keep = { GAMEMODE_SURVIVAL, DEATH_KEEP_ITEMS };
static const GameRules k_creative = { GAMEMODE_CREATIVE, DEATH_NORMAL };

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

static void test_broke(void)
{
    Hotbar hb;
    Bag bag;
    int yes = dropping(5u, 1), no = dropping(5u, 0);

    CHECK_EQ_INT(yes >= 0 && no >= 0, 1);
    hotbar_init(&hb);
    bag_init(&bag);
    CHECK_EQ_INT(use_broke(&hb, &bag, &k_survival, 5u, no, 64, 0, BLOCK_OAK_LEAVES), 0);
    CHECK_EQ_INT(hb.block[5], BLOCK_AIR);
    CHECK_EQ_INT(use_broke(&hb, &bag, &k_survival, 5u, yes, 64, 0, BLOCK_STONE), 0);
    CHECK_EQ_INT(use_broke(&hb, &bag, &k_survival, 5u, yes, 64, 0, BLOCK_AIR), 0);
    CHECK_EQ_INT(hb.block[5], BLOCK_AIR);
    /* Creative: never. */
    CHECK_EQ_INT(use_broke(&hb, &bag, &k_creative, 5u, yes, 64, 0, BLOCK_OAK_LEAVES), 0);
    CHECK_EQ_INT(hb.block[5], BLOCK_AIR);
    /* Survival: into the first empty slot. */
    CHECK_EQ_INT(use_broke(&hb, &bag, &k_keep, 5u, yes, 64, 0, BLOCK_OAK_LEAVES), 1);
    CHECK_EQ_INT(hb.block[5], ITEM_APPLE);
    CHECK_EQ_INT(use_broke(&hb, &bag, &k_survival, 5u, yes, 64, 0, BLOCK_OAK_LEAVES), 1);
    CHECK_EQ_INT(hb.block[6], ITEM_APPLE);
}

static void test_food(void)
{
    Hotbar hb;
    Survival s;

    hotbar_init(&hb);
    survival_init(&s, 64.0f);
    /* A block, or nothing: not food, L places. */
    CHECK_EQ_INT(use_food(&hb, &s, &k_survival), 0);
    hb.chosen = 7;
    CHECK_EQ_INT(use_food(&hb, &s, &k_survival), 0);
    /* An apple, full: not eaten, but L places nothing. */
    hb.block[7] = ITEM_APPLE;
    CHECK_EQ_INT(use_food(&hb, &s, &k_survival), 1);
    CHECK_EQ_INT(hb.block[7], ITEM_APPLE);
    CHECK_EQ_INT(s.food, 20);
    /* Hungry: eaten, the slot empty. */
    s.food = 11;
    CHECK_EQ_INT(use_food(&hb, &s, &k_survival), 1);
    CHECK_EQ_INT(hb.block[7], BLOCK_AIR);
    CHECK_EQ_INT(s.food, 15);
    /* Only the chosen slot's. */
    hb.block[2] = ITEM_APPLE;
    CHECK_EQ_INT(use_food(&hb, &s, &k_survival), 0);
    CHECK_EQ_INT(hb.block[2] == ITEM_APPLE && s.food == 15, 1);
    /* Creative or dead: not eaten. */
    hb.chosen = 2;
    CHECK_EQ_INT(use_food(&hb, &s, &k_creative), 1);
    CHECK_EQ_INT(hb.block[2] == ITEM_APPLE && s.food == 15, 1);
    s.health = 0;
    CHECK_EQ_INT(use_food(&hb, &s, &k_survival), 1);
    CHECK_EQ_INT(hb.block[2] == ITEM_APPLE && s.food == 15, 1);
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
    survival_init(&s, 64.0f);
    s.health = 0;
    s.food = 2;
    use_respawn(&hb, &bag, &s, &k_survival, 72.0f);
    CHECK_EQ_INT(hb.block[0] == BLOCK_AIR && hb.block[4] == BLOCK_AIR && bag.block[3] == BLOCK_AIR, 1);
    CHECK_EQ_INT(s.health == 20 && s.food == 20 && s.top == 72.0f, 1);
    /* KEEP ITEMS: all kept. */
    hotbar_init(&hb);
    bag.block[3] = BLOCK_LOG;
    s.health = 0;
    use_respawn(&hb, &bag, &s, &k_keep, 72.0f);
    CHECK_EQ_INT(hb.block[0] == BLOCK_GRASS && hb.block[4] == BLOCK_SAND && bag.block[3] == BLOCK_LOG, 1);
    CHECK_EQ_INT(s.health, 20);
}

void test_use(void)
{
    test_broke();
    test_food();
    test_respawn();
}
