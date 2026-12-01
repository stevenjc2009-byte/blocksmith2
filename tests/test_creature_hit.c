#include <math.h>
#include <string.h>

#include "block.h"
#include "creature.h"
#include "item.h"
#include "test.h"
#include "tool.h"
#include "use.h"

/* Row 6-01d: R hits animals (creature_hit.c, use_hit()): the ray finds the
 * nearest body in reach and nothing past it, behind or beside it; a pig
 * takes 5 hand hits, 4 wood tool hits or 3 stone ones; each hit flashes it
 * red and knocks it away from the player and up, and it takes no hit while
 * flashing; the flash wears off with time; a kill in survival drops 1 to 3
 * raw pork from its middle and a tool loses a use a hit; creative drops
 * nothing and wears nothing. */

static Creatures s_cs;
static Dropped s_d;
static World s_w;

/* Pig i standing at (x, y, z). */
static Creature *pig(int i, float x, float y, float z)
{
    Creature *c = &s_cs.c[i];

    c->live = true;
    c->kind = CREATURE_PIG;
    c->x = x;
    c->y = y;
    c->z = z;
    c->t = -1.0f;
    c->rng = 1234u + (uint32_t)i;
    return c;
}

static void test_ray(void)
{
    float d = -1.0f;

    creatures_init(&s_cs);
    CHECK_EQ_INT(creature_ray(&s_cs, 0, 1, 0, 0, 0, -1, 5.0f, &d), -1); /* no animals */
    pig(3, 0.0f, 0.0f, -3.0f);
    pig(7, 0.0f, 0.0f, -2.0f);
    CHECK_EQ_INT(creature_ray(&s_cs, 0, 0.5f, 0, 0, 0, -1, 5.0f, &d), 7); /* the nearer */
    CHECK_NEAR(d, 2.0f - creature_half(CREATURE_PIG), 0.001f);
    CHECK_EQ_INT(creature_ray(&s_cs, 0, 0.5f, 0, 0, 0, -4, 5.0f, &d), 7); /* any length */
    CHECK_EQ_INT(creature_ray(&s_cs, 0, 0.5f, 0, 0, 0, 1, 5.0f, &d), -1);  /* behind */
    CHECK_EQ_INT(creature_ray(&s_cs, 0, 0.5f, 0, 0, 0, -1, 1.0f, &d), -1); /* out of reach */
    CHECK_EQ_INT(creature_ray(&s_cs, 2.0f, 0.5f, 0, 0, 0, -1, 5.0f, &d), -1); /* beside */
    CHECK_EQ_INT(creature_ray(&s_cs, 0, creature_height(CREATURE_PIG) + 0.1f, 0, 0, 0, -1, 5.0f, &d),
                 -1); /* over its back */
    CHECK_EQ_INT(creature_ray(&s_cs, 0, 0.5f, 0, 0, 0, 0, 5.0f, &d), -1); /* no way */
    s_cs.c[7].live = false;
    CHECK_EQ_INT(creature_ray(&s_cs, 0, 0.5f, 0, 0, 0, -1, 5.0f, &d), 3); /* dead ones are not hit */
    CHECK_EQ_INT(creature_ray(&s_cs, 0, 3.0f, 0, 0, -1, -1, 5.0f, &d), 3); /* looking down at it */
}

/* Hits it takes to kill a pig with id in the hand, the flash let to wear
 * off between hits. */
static int hits_to_kill(int id)
{
    int n = 0, got;
    Creature *c;

    creatures_init(&s_cs);
    c = pig(0, 0.0f, 0.0f, 0.0f);
    do {
        c->hurt = 0.0f;
        got = creature_hit(&s_cs, 0, creature_damage(id), 1.0f, 0.0f);
        n++;
    } while (got == CREATURE_HIT_HURT && n < 100);
    return got == CREATURE_HIT_KILLED ? n : -1;
}

static void test_damage(void)
{
    CHECK_EQ_INT(creature_health(CREATURE_PIG), 10);
    CHECK_EQ_INT(creature_health(CREATURE_COW), 10); /* row 6-01f */
    CHECK_EQ_INT(creature_health(CREATURE_SHEEP), 8); /* row 6-01g */
    CHECK_EQ_INT(creature_health(CREATURE_CHICKEN), 4); /* row 6-01h */
    CHECK_EQ_INT(creature_health(99), 0);
    CHECK_EQ_INT(creature_damage(BLOCK_AIR), CREATURE_HAND_DAMAGE);
    CHECK_EQ_INT(creature_damage(BLOCK_DIRT), CREATURE_HAND_DAMAGE);
    CHECK_EQ_INT(creature_damage(ITEM_APPLE), CREATURE_HAND_DAMAGE);
    CHECK_EQ_INT(creature_damage(ITEM_WOOD_AXE), CREATURE_WOOD_DAMAGE);
    CHECK_EQ_INT(creature_damage(ITEM_WOOD_SHOVEL), CREATURE_WOOD_DAMAGE);
    CHECK_EQ_INT(creature_damage(ITEM_STONE_PICKAXE), CREATURE_STONE_DAMAGE);
    CHECK_EQ_INT(creature_damage(ITEM_STONE_AXE), CREATURE_STONE_DAMAGE);
    CHECK_EQ_INT(hits_to_kill(BLOCK_AIR), 5);
    CHECK_EQ_INT(hits_to_kill(ITEM_WOOD_PICKAXE), 4);
    CHECK_EQ_INT(hits_to_kill(ITEM_STONE_SHOVEL), 3);
}

static void test_flash_and_knock(void)
{
    Creature *c;

    creatures_init(&s_cs);
    c = pig(0, 0.0f, 0.0f, 0.0f);
    CHECK_EQ_INT(creature_hit(&s_cs, 0, 2, 0.0f, -2.0f), CREATURE_HIT_HURT);
    CHECK_NEAR(c->hurt, CREATURE_HURT_TIME, 0.0001f);
    CHECK_EQ_INT(c->harm, 2);
    CHECK_NEAR(c->vx, 0.0f, 0.0001f);
    CHECK_NEAR(c->vz, -CREATURE_KNOCK_SPEED, 0.0001f); /* away from the player, the way it was hit */
    CHECK_NEAR(c->vy, CREATURE_KNOCK_UP, 0.0001f);
    CHECK_EQ_INT(creature_hit(&s_cs, 0, 2, 0.0f, -1.0f), CREATURE_HIT_NONE); /* still flashing */
    CHECK_EQ_INT(c->harm, 2);
    CHECK_EQ_INT(creature_hit(&s_cs, 1, 2, 0.0f, -1.0f), CREATURE_HIT_NONE); /* not live */
    CHECK_EQ_INT(creature_hit(&s_cs, -1, 2, 0.0f, -1.0f), CREATURE_HIT_NONE);
    CHECK_EQ_INT(creature_hit(&s_cs, CREATURE_MAX, 2, 0.0f, -1.0f), CREATURE_HIT_NONE);

    /* The flash wears off as it steps (out of loaded land it stands still). */
    test_world_cleared(&s_w);
    c->x = 1e6f;
    creatures_step(&s_cs, &s_w, 0.3f);
    CHECK_NEAR(c->hurt, CREATURE_HURT_TIME - 0.3f, 0.0001f);
    creatures_step(&s_cs, &s_w, 0.3f);
    CHECK_NEAR(c->hurt, 0.0f, 0.0001f);
    CHECK_EQ_INT(creature_hit(&s_cs, 0, 2, 3.0f, 4.0f), CREATURE_HIT_HURT);
    CHECK_NEAR(c->vx, 0.6f * CREATURE_KNOCK_SPEED, 0.0001f);
    CHECK_NEAR(c->vz, 0.8f * CREATURE_KNOCK_SPEED, 0.0001f);
}

static void test_meat(void)
{
    uint32_t r;
    int seen[CREATURE_MEAT_MAX + 2] = { 0 }, bad = 0, k;

    CHECK_EQ_INT(creature_meat(CREATURE_PIG), ITEM_RAW_PORK);
    CHECK_EQ_INT(creature_meat(CREATURE_COW), ITEM_RAW_BEEF); /* row 6-01f */
    CHECK_EQ_INT(creature_meat(CREATURE_SHEEP), ITEM_RAW_MUTTON); /* row 6-01g */
    CHECK_EQ_INT(creature_meat(CREATURE_CHICKEN), ITEM_RAW_CHICKEN); /* row 6-01h */
    CHECK_EQ_INT(creature_meat(99), BLOCK_AIR);
    CHECK_EQ_INT(creature_meat(CREATURE_GHOUL), BLOCK_AIR); /* row 6-02: monsters drop nothing yet */
    CHECK_EQ_INT(creature_meat(CREATURE_CRAWLER), BLOCK_AIR);
    CHECK_EQ_INT(creature_health(CREATURE_GHOUL), CREATURE_GHOUL_HEALTH);
    CHECK_EQ_INT(creature_health(CREATURE_CRAWLER), CREATURE_CRAWLER_HEALTH);
    for (r = 0; r < 3000; r++) {
        int n = creature_meat_count(r * 7919u);

        bad += n < 1 || n > CREATURE_MEAT_MAX;
        if (n >= 1 && n <= CREATURE_MEAT_MAX)
            seen[n]++;
    }
    CHECK_EQ_INT(bad, 0);
    for (k = 1; k <= CREATURE_MEAT_MAX; k++)
        CHECK_EQ_INT(seen[k] > 600, 1); /* each count comes up often */
}

/* The meat lying in s_d. */
static int meat_dropped(float *y)
{
    int k, n = 0;

    for (k = 0; k < DROPPED_MAX; k++)
        if (s_d.d[k].live && s_d.d[k].id == ITEM_RAW_PORK) {
            n += s_d.d[k].count;
            *y = s_d.d[k].y;
        }
    return n;
}

static void test_use_hit(void)
{
    GameRules r;
    Hotbar hb;
    Creature *c;
    float y = 0.0f;
    int k, got = CREATURE_HIT_NONE, n;

    gamerules_new(&r); /* survival */
    memset(&hb, 0, sizeof hb);
    hb.block[0] = ITEM_STONE_AXE;
    hb.count[0] = tool_uses(ITEM_STONE_AXE);
    creatures_init(&s_cs);
    dropped_init(&s_d);
    c = pig(5, 4.0f, 10.0f, -6.0f);
    for (k = 0; k < 3; k++) {
        c->hurt = 0.0f;
        got = use_hit(&s_d, &s_cs, &hb, &r, 5, 0.0f, -1.0f);
    }
    CHECK_EQ_INT(got, CREATURE_HIT_KILLED);
    CHECK_EQ_INT(c->live, 0);
    CHECK_EQ_INT(hb.count[0], tool_uses(ITEM_STONE_AXE) - 3); /* a use a hit */
    n = meat_dropped(&y);
    CHECK_EQ_INT(n, creature_meat_count(c->rng));
    CHECK_EQ_INT(n >= 1 && n <= CREATURE_MEAT_MAX, 1);
    CHECK_NEAR(y, 10.0f + creature_height(CREATURE_PIG) * 0.5f, 0.0001f); /* from its middle */
    CHECK_EQ_INT(use_hit(&s_d, &s_cs, &hb, &r, 5, 0.0f, -1.0f), CREATURE_HIT_NONE); /* gone */
    CHECK_EQ_INT(hb.count[0], tool_uses(ITEM_STONE_AXE) - 3); /* a miss wears nothing */

    /* A hand: nothing worn, a block in the hand stays. */
    hb.block[0] = BLOCK_DIRT;
    hb.count[0] = 5;
    c = pig(6, 0.0f, 10.0f, 0.0f);
    CHECK_EQ_INT(use_hit(&s_d, &s_cs, &hb, &r, 6, 1.0f, 0.0f), CREATURE_HIT_HURT);
    CHECK_EQ_INT(hb.count[0], 5);

    /* fxi-: a fishing rod hits as a hand, so it wears nothing either. */
    hb.block[0] = ITEM_FISHING_ROD;
    hb.count[0] = TOOL_ROD_USES;
    c->hurt = 0.0f;
    CHECK_EQ_INT(use_hit(&s_d, &s_cs, &hb, &r, 6, 1.0f, 0.0f) != CREATURE_HIT_NONE, 1);
    CHECK_EQ_INT(hb.count[0], TOOL_ROD_USES);

    /* Creative: it dies, but drops nothing and wears nothing. */
    r.mode = GAMEMODE_CREATIVE;
    dropped_init(&s_d);
    hb.block[0] = ITEM_WOOD_PICKAXE;
    hb.count[0] = 1;
    c = pig(7, 0.0f, 10.0f, 0.0f);
    for (k = 0; k < 4; k++) {
        c->hurt = 0.0f;
        got = use_hit(&s_d, &s_cs, &hb, &r, 7, 1.0f, 0.0f);
    }
    CHECK_EQ_INT(got, CREATURE_HIT_KILLED);
    CHECK_EQ_INT(c->live, 0);
    CHECK_EQ_INT(hb.count[0], 1);
    CHECK_EQ_INT(dropped_live(&s_d), 0);
}

void test_creature_hit(void)
{
    test_ray();
    test_damage();
    test_flash_and_knock();
    test_meat();
    test_use_hit();
}
