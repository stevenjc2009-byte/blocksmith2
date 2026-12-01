#include <string.h>

#include "creature.h"
#include "dropped.h"
#include "enchant.h"
#include "gamemode.h"
#include "item.h"
#include "survival.h"
#include "test.h"
#include "tool.h"
#include "use.h"
#include "xp.h"

/* Row 9-08: a sword's sweep. A hit that lands on one creature with a sword,
 * the player on the ground, hurts each other creature within a block of it
 * by one point; not the target again, not from the air, not with anything
 * but a sword. (survive.c, which calls it, is 3DS code.) */

static const GameRules k_survival = { GAMEMODE_SURVIVAL, DEATH_NORMAL };
static const GameRules k_creative = { GAMEMODE_CREATIVE, DEATH_NORMAL };

static Creatures s_cs;
static Dropped s_d;

static void spawn(int i, float x, float y, float z)
{
    Creature *c = &s_cs.c[i];

    memset(c, 0, sizeof *c);
    c->live = true;
    c->kind = CREATURE_COW; /* health 10, 1.4 tall */
    c->x = x;
    c->y = y;
    c->z = z;
    c->t = -1.0f;
    c->rng = 77u;
}

static int harm_half(int i)
{
    return s_cs.c[i].harm * 2 + s_cs.c[i].half;
}

static int drops(void)
{
    int k, n = 0;

    for (k = 0; k < DROPPED_MAX; k++)
        n += s_d.d[k].live;
    return n;
}

/* The scene: the target (0) at the origin, one 0.9 away (1), one 1.2 away (2),
 * one 0.5 away but 3 up (3), one 0.6 on the far side (4); the player's eye 1.5
 * behind the target. Hit the target with id, then sweep. */
static void scene(void)
{
    creatures_init(&s_cs);
    dropped_init(&s_d);
    spawn(0, 0.0f, 64.0f, 0.0f);
    spawn(1, 0.9f, 64.0f, 0.0f);
    spawn(2, 0.0f, 64.0f, 1.2f);
    spawn(3, 0.5f, 67.0f, 0.0f);
    spawn(4, -0.6f, 64.0f, 0.0f);
}

static int sweep(int id, bool grounded, const GameRules *r, int *xp)
{
    int got = creature_hit_half(&s_cs, 0, creature_damage_half(id), 1.0f, 0.0f);

    CHECK_EQ_INT(got, CREATURE_HIT_HURT);
    return use_sweep(&s_d, &s_cs, r, id, 0, -1.5f, 65.5f, 0.0f, grounded, xp);
}

static void range(void)
{
    int xp = -1, hits;

    scene();
    CHECK_EQ_INT(USE_SWEEP_HALF, 2); /* one point: half a heart */
    hits = sweep(ITEM_IRON_SWORD, true, &k_survival, &xp);
    CHECK_EQ_INT(hits, 2);                    /* 1 and 4 only */
    CHECK_EQ_INT(harm_half(1), 2);            /* one point */
    CHECK_EQ_INT(harm_half(4), 2);
    CHECK_EQ_INT(harm_half(2), 0);            /* 1.2 away: out of range */
    CHECK_EQ_INT(harm_half(3), 0);            /* 3 blocks up */
    CHECK_EQ_INT(harm_half(0), 12);           /* the target took its own hit and no sweep: 6 points */
    CHECK_EQ_INT(xp, 0);
    CHECK_EQ_INT(s_cs.c[1].hurt > 0.0f && s_cs.c[4].hurt > 0.0f, 1); /* they flash */
    CHECK_EQ_INT(s_cs.c[1].vx > 0.0f && s_cs.c[4].vx > 0.0f, 1);     /* both knocked away from the player */
    /* Nothing sweeps twice in one hit: a second sweep spares the flashing ones. */
    CHECK_EQ_INT(use_sweep(&s_d, &s_cs, &k_survival, ITEM_IRON_SWORD, 0, -1.5f, 65.5f, 0.0f, true, NULL), 0);
    CHECK_EQ_INT(harm_half(1), 2);
    /* The reach: a creature out of 3 blocks of the eye is left, even close to the target. */
    scene();
    spawn(1, 0.9f, 64.0f, 0.0f);
    hits = creature_hit_half(&s_cs, 0, 8, 1.0f, 0.0f);
    CHECK_EQ_INT(hits, CREATURE_HIT_HURT);
    CHECK_EQ_INT(use_sweep(&s_d, &s_cs, &k_survival, ITEM_IRON_SWORD, 0, -4.0f, 65.5f, 0.0f, true, NULL), 0);
    CHECK_EQ_INT(harm_half(1), 0);
    /* A creature not alive is not hit, and a bad target does nothing. */
    scene();
    s_cs.c[1].live = false;
    CHECK_EQ_INT(sweep(ITEM_IRON_SWORD, true, &k_survival, NULL), 1);
    CHECK_EQ_INT(use_sweep(&s_d, &s_cs, &k_survival, ITEM_IRON_SWORD, -1, 0.0f, 0.0f, 0.0f, true, NULL), 0);
    CHECK_EQ_INT(use_sweep(&s_d, &s_cs, &k_survival, ITEM_IRON_SWORD, CREATURE_MAX, 0.0f, 0.0f, 0.0f, true, NULL), 0);
}

static void gates(void)
{
    static const int k_swords[5] = { ITEM_WOOD_SWORD, ITEM_STONE_SWORD, ITEM_IRON_SWORD, ITEM_GOLD_SWORD,
                                     ITEM_DIAMOND_SWORD };
    static const int k_not[9] = { BLOCK_AIR, ITEM_WOOD_AXE, ITEM_STONE_PICKAXE, ITEM_IRON_PICKAXE, ITEM_STONE_SHOVEL,
                                  ITEM_WOOD_HOE, ITEM_FISHING_ROD, ITEM_STICK, BLOCK_STONE };
    int i;

    for (i = 0; i < 5; i++) { /* every sword, and each one enchanted */
        scene();
        CHECK_EQ_INT(sweep(k_swords[i], true, &k_survival, NULL), 2);
        scene();
        CHECK_EQ_INT(sweep(ench_apply(k_swords[i], ENCH_SHARPNESS, 3), true, &k_survival, NULL), 2);
        scene();
        CHECK_EQ_INT(sweep(ench_apply(k_swords[i], ENCH_UNBREAKING, 1), true, &k_creative, NULL), 2);
    }
    for (i = 0; i < 9; i++) { /* nothing but a sword */
        scene();
        CHECK_EQ_INT(sweep(k_not[i], true, &k_survival, NULL), 0);
        CHECK_EQ_INT(harm_half(1) + harm_half(4), 0);
    }
    scene(); /* airborne */
    CHECK_EQ_INT(sweep(ITEM_DIAMOND_SWORD, false, &k_survival, NULL), 0);
    CHECK_EQ_INT(harm_half(1) + harm_half(4), 0);
}

static void kills(void)
{
    int xp = 0;
    Survival s;

    scene();
    s_cs.c[1].harm = 9; /* one point from dead */
    s_cs.c[4].harm = 5;
    CHECK_EQ_INT(sweep(ITEM_STONE_SWORD, true, &k_survival, &xp), 2);
    CHECK_EQ_INT(s_cs.c[1].live, 0);
    CHECK_EQ_INT(s_cs.c[4].live, 1);
    CHECK_EQ_INT(harm_half(4), 12);
    CHECK_EQ_INT(drops() >= 1, 1);                 /* a cow's beef (and maybe leather) */
    CHECK_EQ_INT(xp, xp_for_kill(CREATURE_COW));   /* the experience of the one killed */
    CHECK_EQ_INT(xp > 0, 1);
    survival_init(&s, 64.0f);
    xp_add(&s, xp);
    CHECK_EQ_INT(s.xp_points + s.xp_level > 0, 1);
    /* Creative: it dies, nothing drops, no experience. */
    scene();
    s_cs.c[1].harm = 9;
    xp = 7;
    CHECK_EQ_INT(sweep(ITEM_STONE_SWORD, true, &k_creative, &xp), 2);
    CHECK_EQ_INT(s_cs.c[1].live, 0);
    CHECK_EQ_INT(drops(), 0);
    CHECK_EQ_INT(xp, 0);
    /* Half points are each creature's own: Sharpness on the hit leaves the target's half alone. */
    scene();
    s_cs.c[1].half = 1;
    CHECK_EQ_INT(sweep(ench_apply(ITEM_IRON_SWORD, ENCH_SHARPNESS, 2), true, &k_survival, NULL), 2);
    CHECK_EQ_INT(harm_half(1), 3);  /* its owed half and the sweep's point */
    CHECK_EQ_INT(harm_half(0), 15); /* 6 + 1.5 points, never swept */
}

void test_sweep(void)
{
    range();
    gates();
    kills();
}
