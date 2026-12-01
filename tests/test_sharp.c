#include "creature.h"
#include "enchant.h"
#include "item.h"
#include "test.h"
#include "tool.h"

/* Row 9-01: Sharpness adds Minecraft's 0.5 * level + 0.5 (1, 1.5, 2), so
 * hits are counted in half points and a creature keeps the odd half. */

static Creatures s_cs;

static void spawn(int i)
{
    Creature *c = &s_cs.c[i];

    c->live = true;
    c->kind = CREATURE_COW; /* health 10: a hit that does not kill is the point */
    c->harm = 0;
    c->half = 0;
    c->hurt = 0.0f;
}

/* Harm in half points after n hits with id on creature 0. */
static int harm_after(int id, int n)
{
    int k;

    creatures_init(&s_cs);
    spawn(0);
    for (k = 0; k < n; k++) {
        s_cs.c[0].hurt = 0.0f;
        creature_hit_half(&s_cs, 0, creature_damage_half(id), 1.0f, 0.0f);
    }
    return s_cs.c[0].harm * 2 + s_cs.c[0].half;
}

static void sharp_totals(void)
{
    static const int k_tool[4] = { ITEM_WOOD_SWORD, ITEM_STONE_SWORD, ITEM_WOOD_AXE, ITEM_STONE_AXE };
    int t, level, ok = 1;

    for (t = 0; t < 4; t++) {
        int base = creature_damage(k_tool[t]); /* whole points */

        CHECK_EQ_INT(creature_damage_half(k_tool[t]), base * 2);
        for (level = 1; level <= ENCH_LEVEL_MAX; level++) {
            int id = ench_apply(k_tool[t], ENCH_SHARPNESS, level);

            ok &= id != BLOCK_AIR;
            ok &= ench_damage_half(id) == level + 1;
            ok &= creature_damage_half(id) == base * 2 + level + 1;
            ok &= harm_after(id, 1) == base * 2 + level + 1;
            /* two hits: 2 * base + 2 * (0.5 * level + 0.5), no half lost */
            ok &= harm_after(id, 2) == base * 4 + 2 * (level + 1);
        }
    }
    CHECK_EQ_INT(ok, 1);
    /* Sharpness II, wood sword (4): 5.5 then 11 -> 4*2+3 = 11 whole after two hits */
    CHECK_EQ_INT(harm_after(ench_apply(ITEM_WOOD_SWORD, ENCH_SHARPNESS, 2), 2), 4 * 4 + 6);
    /* No Sharpness: nothing odd. */
    CHECK_EQ_INT(harm_after(ITEM_STONE_SWORD, 2), 20);
    CHECK_EQ_INT(ench_damage_half(ench_apply(ITEM_STONE_AXE, ENCH_EFFICIENCY, 2)), 0);
}

/* The half is each creature's own: a Sharpness II axe hit on A leaves a
 * half owed by A only. */
static void test_sharp_own(void)
{
    int id = ench_apply(ITEM_WOOD_AXE, ENCH_SHARPNESS, 2); /* 3 + 1.5 */

    creatures_init(&s_cs);
    spawn(0);
    spawn(1);
    creature_hit_half(&s_cs, 0, creature_damage_half(id), 1.0f, 0.0f);
    CHECK_EQ_INT(s_cs.c[0].harm * 2 + s_cs.c[0].half, 9);
    creature_hit_half(&s_cs, 1, creature_damage_half(id), 1.0f, 0.0f);
    CHECK_EQ_INT(s_cs.c[1].harm * 2 + s_cs.c[1].half, 9); /* not 10: B owes its own half */
    CHECK_EQ_INT(s_cs.c[1].half, 1);
    s_cs.c[0].hurt = 0.0f;
    creature_hit_half(&s_cs, 0, creature_damage_half(id), 1.0f, 0.0f);
    CHECK_EQ_INT(s_cs.c[0].harm, 9); /* 3 + 1.5 twice */
    CHECK_EQ_INT(s_cs.c[0].half, 0);
    CHECK_EQ_INT(s_cs.c[1].harm * 2 + s_cs.c[1].half, 9); /* A's hits did not touch B */
}

void test_sharp(void)
{
    sharp_totals();
    test_sharp_own();
}
