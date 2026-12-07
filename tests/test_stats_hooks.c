#include <string.h>

#include "bag.h"
#include "block.h"
#include "craft.h"
#include "craft_list.h"
#include "creature.h"
#include "hotbar.h"
#include "item.h"
#include "stats.h"
#include "survival.h"
#include "test.h"
#include "use.h"

/* Row 7-06: where the game counts each stat into the open world's stats
 * (stats_live()): a block broken (either mode, never air), a block placed,
 * food eaten (only when it is), an animal or a monster killed (only the
 * killing hit), a death (once, by a hit or a fall), and what crafting makes
 * (every item of it, in the grid or from the list). */

static const GameRules k_survival = { GAMEMODE_SURVIVAL, DEATH_NORMAL };
static const GameRules k_creative = { GAMEMODE_CREATIVE, DEATH_NORMAL };

static Dropped s_d;
static Creatures s_cs;

static uint32_t live(int which)
{
    return stats_live()->n[which];
}

/* Everything else still 0 besides which? */
static int only2(int which, int also)
{
    int i;

    for (i = 0; i < STATS_COUNT; i++)
        if (i != which && i != also && live(i) != 0)
            return 0;
    return 1;
}

static int only(int which)
{
    return only2(which, which);
}

static void test_broke_placed(void)
{
    Hotbar hb;

    stats_init(stats_live());
    dropped_init(&s_d);
    use_broke(&s_d, &k_survival, 1, 0, 10, 0, BLOCK_STONE, BLOCK_AIR, BLOCK_AIR);
    CHECK_EQ_INT((int)live(STATS_BROKEN), 1);
    use_broke(&s_d, &k_creative, 1, 0, 10, 0, BLOCK_DIRT, BLOCK_AIR, BLOCK_AIR);
    CHECK_EQ_INT((int)live(STATS_BROKEN), 2); /* creative counts too */
    use_broke(&s_d, &k_survival, 1, 0, 10, 0, BLOCK_AIR, BLOCK_AIR, BLOCK_AIR);
    CHECK_EQ_INT((int)live(STATS_BROKEN), 2); /* air is no block */
    CHECK_EQ_INT(only(STATS_BROKEN), 1);

    stats_init(stats_live());
    hotbar_init(&hb);
    use_placed(&hb, &k_survival);
    CHECK_EQ_INT((int)live(STATS_PLACED), 1);
    use_placed(&hb, &k_creative);
    CHECK_EQ_INT((int)live(STATS_PLACED), 2);
    CHECK_EQ_INT(only(STATS_PLACED), 1);
}

static void test_food(void)
{
    Hotbar hb;
    Survival s;

    stats_init(stats_live());
    hotbar_init(&hb);
    survival_init(&s, 64.0f);
    hb.block[hb.chosen] = ITEM_APPLE;
    hb.count[hb.chosen] = 3;
    /* Full: not eaten, not counted. */
    CHECK_EQ_INT(use_food(&hb, &s, &k_survival), 1);
    CHECK_EQ_INT((int)live(STATS_EATEN), 0);
    s.food = 5;
    CHECK_EQ_INT(use_food(&hb, &s, &k_survival), 1);
    CHECK_EQ_INT((int)live(STATS_EATEN), 1);
    CHECK_EQ_INT(hb.count[hb.chosen], 2);
    /* Creative never eats. */
    s.food = 5;
    CHECK_EQ_INT(use_food(&hb, &s, &k_creative), 1);
    CHECK_EQ_INT((int)live(STATS_EATEN), 1);
    /* Not food: nothing. */
    hb.block[hb.chosen] = BLOCK_DIRT;
    CHECK_EQ_INT(use_food(&hb, &s, &k_survival), 0);
    CHECK_EQ_INT((int)live(STATS_EATEN), 1);
    CHECK_EQ_INT(only(STATS_EATEN), 1);
}

/* Creature i of kind, one hit from dead (or at full health). */
static void creature(int i, int kind, bool nearly_dead)
{
    Creature *c = &s_cs.c[i];

    c->live = true;
    c->kind = kind;
    c->x = c->z = 0.0f;
    c->y = 10.0f;
    c->t = -1.0f;
    c->hurt = 0.0f;
    c->rng = 99u + (uint32_t)i;
    c->harm = nearly_dead ? creature_health(kind) - 1 : 0;
}

static void test_kills(void)
{
    Hotbar hb;

    stats_init(stats_live());
    memset(&hb, 0, sizeof hb);
    creatures_init(&s_cs);
    dropped_init(&s_d);
    /* A hit that only hurts counts nothing. */
    creature(1, CREATURE_PIG, false);
    CHECK_EQ_INT(use_hit(&s_d, &s_cs, &hb, &k_survival, 1, 1.0f, 0.0f), CREATURE_HIT_HURT);
    CHECK_EQ_INT((int)(live(STATS_ANIMALS) + live(STATS_MONSTERS)), 0);
    /* The killing hit on an animal: ANIMALS, not MONSTERS. */
    creature(2, CREATURE_COW, true);
    CHECK_EQ_INT(use_hit(&s_d, &s_cs, &hb, &k_survival, 2, 1.0f, 0.0f), CREATURE_HIT_KILLED);
    CHECK_EQ_INT((int)live(STATS_ANIMALS), 1);
    CHECK_EQ_INT((int)live(STATS_MONSTERS), 0);
    /* A miss on the dead one: nothing. */
    CHECK_EQ_INT(use_hit(&s_d, &s_cs, &hb, &k_survival, 2, 1.0f, 0.0f), CREATURE_HIT_NONE);
    CHECK_EQ_INT((int)live(STATS_ANIMALS), 1);
    /* Monsters: MONSTERS, not ANIMALS; creative kills count too. */
    creature(3, CREATURE_GHOUL, true);
    CHECK_EQ_INT(use_hit(&s_d, &s_cs, &hb, &k_survival, 3, 1.0f, 0.0f), CREATURE_HIT_KILLED);
    creature(4, CREATURE_CRAWLER, true);
    CHECK_EQ_INT(use_hit(&s_d, &s_cs, &hb, &k_creative, 4, 1.0f, 0.0f), CREATURE_HIT_KILLED);
    CHECK_EQ_INT((int)live(STATS_MONSTERS), 2);
    CHECK_EQ_INT((int)live(STATS_ANIMALS), 1);
    creature(5, CREATURE_CHICKEN, true);
    CHECK_EQ_INT(use_hit(&s_d, &s_cs, &hb, &k_creative, 5, 1.0f, 0.0f), CREATURE_HIT_KILLED);
    CHECK_EQ_INT((int)live(STATS_ANIMALS), 2);
    CHECK_EQ_INT((int)live(STATS_MONSTERS), 2);
}

static void test_deaths(void)
{
    Survival s;

    stats_init(stats_live());
    survival_init(&s, 64.0f);
    /* A hit that leaves some health: no death. */
    CHECK_EQ_INT(survival_hurt(&s, &k_survival, 3), 3);
    CHECK_EQ_INT((int)live(STATS_DEATHS), 0);
    /* The hit that ends it: one death, and hits after it add none. */
    survival_hurt(&s, &k_survival, 40);
    CHECK_EQ_INT((int)live(STATS_DEATHS), 1);
    survival_hurt(&s, &k_survival, 2);
    CHECK_EQ_INT((int)live(STATS_DEATHS), 1);
    /* Creative takes no hits. */
    survival_init(&s, 64.0f);
    survival_hurt(&s, &k_creative, 40);
    CHECK_EQ_INT((int)live(STATS_DEATHS), 1);
    /* A fall of 4 blocks hurts but does not kill. */
    survival_init(&s, 68.0f);
    survival_step(&s, &k_survival, 64.0f, true, false, 0.0f);
    CHECK_EQ_INT(s.health > 0 && s.health < SURVIVAL_MAX, 1);
    CHECK_EQ_INT((int)live(STATS_DEATHS), 1);
    /* A fall of 90 kills: one death, and the frames after add none. */
    survival_init(&s, 154.0f);
    survival_step(&s, &k_survival, 64.0f, true, false, 0.1f);
    CHECK_EQ_INT(survival_dead(&s), 1);
    CHECK_EQ_INT((int)live(STATS_DEATHS), 2);
    survival_step(&s, &k_survival, 64.0f, true, false, 0.1f);
    survival_step(&s, &k_survival, 64.0f, true, false, 0.1f);
    CHECK_EQ_INT((int)live(STATS_DEATHS), 2);
    /* Starving never kills (health stops at 1). */
    survival_init(&s, 64.0f);
    s.food = 0;
    survival_step(&s, &k_survival, 64.0f, true, false, 10000.0f);
    CHECK_EQ_INT(s.health, 1);
    CHECK_EQ_INT((int)live(STATS_DEATHS), 2);
    CHECK_EQ_INT(only2(STATS_DEATHS, STATS_DAMAGE), 1); /* hits also count as damage taken */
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

static void test_crafted(void)
{
    static const Recipe four = { 1, 1, { BLOCK_SAND }, BLOCK_GRAVEL, 4 };
    Craft c;
    Hotbar hb;
    Bag bag;

    stats_init(stats_live());
    /* The grid: one log makes four planks, all four counted. */
    empty(&hb, &bag);
    craft_init(&c);
    craft_press(&c, &hb, &bag, CRAFT_TAB_X + CRAFT_TAB_W / 2, CRAFT_TAB_Y + CRAFT_TAB_H / 2);
    c.cell[4] = BLOCK_SPRUCE_LOG;
    c.count[4] = 2;
    CHECK_EQ_INT(craft_make(&c, &hb, &bag), 1);
    CHECK_EQ_INT((int)live(STATS_CRAFTED), 4);
    CHECK_EQ_INT(craft_make(&c, &hb, &bag), 1);
    CHECK_EQ_INT((int)live(STATS_CRAFTED), 8);
    CHECK_EQ_INT(craft_make(&c, &hb, &bag), 0); /* nothing left: nothing made */
    CHECK_EQ_INT((int)live(STATS_CRAFTED), 8);
    /* The list: what the recipe makes. */
    empty(&hb, &bag);
    bag.block[0] = BLOCK_SAND;
    bag.count[0] = 1;
    CHECK_EQ_INT(craft_list_make(&four, &hb, &bag), 1);
    CHECK_EQ_INT((int)live(STATS_CRAFTED), 12);
    CHECK_EQ_INT(craft_list_make(&four, &hb, &bag), 0); /* no sand left */
    CHECK_EQ_INT((int)live(STATS_CRAFTED), 12);
    CHECK_EQ_INT(only(STATS_CRAFTED), 1);
    stats_init(stats_live());
}

void test_stats_hooks(void)
{
    test_broke_placed();
    test_food();
    test_kills();
    test_deaths();
    test_crafted();
}
