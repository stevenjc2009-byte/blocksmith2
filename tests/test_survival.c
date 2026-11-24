#include "gamemode.h"
#include "survival.h"
#include "test.h"

/* Row 5-04: health and hunger in a survival world: falls hurt, food runs
 * down, a full bar heals, an empty one starves (never to death), eating
 * fills it, and a creative world is never touched. */

static const GameRules k_survival = { GAMEMODE_SURVIVAL, DEATH_NORMAL };
static const GameRules k_creative = { GAMEMODE_CREATIVE, DEATH_NORMAL };

/* A fall from y 80 by `drop` blocks, a frame at a time as the game sees it:
 * standing, then in the air on the way down, then landed. */
static int fall(Survival *s, const GameRules *r, float drop, bool water)
{
    int hurt = 0;
    float y;

    hurt += survival_step(s, r, 80.0f, true, false, 0.0f);
    for (y = 80.0f; y > 80.0f - drop; y -= 0.7f)
        hurt += survival_step(s, r, y, false, false, 0.0f);
    hurt += survival_step(s, r, 80.0f - drop, !water, water, 0.0f);
    return hurt;
}

static void test_new(void)
{
    Survival s;

    survival_init(&s, 70.0f);
    CHECK_EQ_INT(s.health, 20);
    CHECK_EQ_INT(s.food, 20);
    CHECK_EQ_INT(SURVIVAL_MAX, 20);
    CHECK_EQ_INT(survival_dead(&s), 0);
}

static void test_falls(void)
{
    static const struct { float drop; int hurt; } k[] = {
        { 1.0f, 0 }, { 2.5f, 0 }, { 3.0f, 0 }, { 3.5f, 1 }, { 4.0f, 1 },
        { 4.2f, 2 }, { 5.0f, 2 }, { 10.0f, 7 }, { 12.5f, 10 },
    };
    Survival s;
    unsigned i;

    for (i = 0; i < sizeof k / sizeof k[0]; i++) {
        survival_init(&s, 80.0f);
        CHECK_EQ_INT(fall(&s, &k_survival, k[i].drop, false), k[i].hurt);
        CHECK_EQ_INT(s.health, 20 - k[i].hurt);
    }
    /* A rise before the fall counts from the top: a hop (1.26) up, 3 down
     * from the top lands 1.74 below the start and hurts nothing; from
     * 3.5 above where it lands, one. */
    survival_init(&s, 80.0f);
    survival_step(&s, &k_survival, 80.0f, true, false, 0.0f);
    survival_step(&s, &k_survival, 80.9f, false, false, 0.0f);
    survival_step(&s, &k_survival, 81.5f, false, false, 0.0f);
    survival_step(&s, &k_survival, 80.0f, false, false, 0.0f);
    CHECK_EQ_INT(survival_step(&s, &k_survival, 78.0f, true, false, 0.0f), 1);
    /* Walking along the ground, up and down one-block steps: never hurt. */
    survival_init(&s, 64.0f);
    CHECK_EQ_INT(survival_step(&s, &k_survival, 65.0f, true, false, 0.1f) +
                 survival_step(&s, &k_survival, 64.0f, true, false, 0.1f) +
                 survival_step(&s, &k_survival, 63.0f, true, false, 0.1f), 0);
    /* Into water: nothing, however far. */
    survival_init(&s, 80.0f);
    CHECK_EQ_INT(fall(&s, &k_survival, 30.0f, true), 0);
    CHECK_EQ_INT(s.health, 20);
    /* Out of water after a long fall into it, then onto the bank: nothing. */
    CHECK_EQ_INT(survival_step(&s, &k_survival, 50.5f, true, false, 0.0f), 0);
    /* A long fall kills, and health stays 0. */
    survival_init(&s, 80.0f);
    CHECK_EQ_INT(fall(&s, &k_survival, 40.0f, false), 37);
    CHECK_EQ_INT(s.health, 0);
    CHECK_EQ_INT(survival_dead(&s), 1);
    /* Dead: nothing more hurts. */
    CHECK_EQ_INT(fall(&s, &k_survival, 10.0f, false), 0);
    CHECK_EQ_INT(s.health, 0);
    /* Creative: never hurt. */
    survival_init(&s, 80.0f);
    CHECK_EQ_INT(fall(&s, &k_creative, 40.0f, false), 0);
    CHECK_EQ_INT(s.health, 20);
}

static void test_hunger(void)
{
    Survival s;
    int i;

    survival_init(&s, 64.0f);
    for (i = 0; i < 59; i++)
        survival_step(&s, &k_survival, 64.0f, true, false, 1.0f);
    CHECK_EQ_INT(s.food, 20); /* 59 s */
    survival_step(&s, &k_survival, 64.0f, true, false, 1.0f);
    CHECK_EQ_INT(s.food, 19); /* 60 s */
    /* In frames of a 30th of a second: a second short of 19 more minutes
     * leaves 1, a second past leaves none (adding up 34,000 frames in a
     * float drifts by a few of them). */
    for (i = 0; i < 19 * 60 * 30 - 30; i++)
        survival_step(&s, &k_survival, 64.0f, true, false, 1.0f / 30.0f);
    CHECK_EQ_INT(s.food, 1);
    for (i = 0; i < 60; i++)
        survival_step(&s, &k_survival, 64.0f, true, false, 1.0f / 30.0f);
    CHECK_EQ_INT(s.food, 0);
    /* Creative: no hunger. */
    survival_init(&s, 64.0f);
    for (i = 0; i < 600; i++)
        survival_step(&s, &k_creative, 64.0f, true, false, 1.0f);
    CHECK_EQ_INT(s.food, 20);
    CHECK_EQ_INT(s.health, 20);
}

static void test_heal_and_starve(void)
{
    Survival s;
    int i;

    /* Food 18 or more: one health back every 4 s, up to 20. */
    survival_init(&s, 64.0f);
    s.health = 10;
    s.food = 18;
    for (i = 0; i < 3; i++)
        survival_step(&s, &k_survival, 64.0f, true, false, 1.0f);
    CHECK_EQ_INT(s.health, 10);
    survival_step(&s, &k_survival, 64.0f, true, false, 1.0f);
    CHECK_EQ_INT(s.health, 11);
    for (i = 0; i < 40; i++)
        survival_step(&s, &k_survival, 64.0f, true, false, 1.0f);
    CHECK_EQ_INT(s.health, 20);
    /* Food 17: no healing. */
    survival_init(&s, 64.0f);
    s.health = 10;
    s.food = 17;
    for (i = 0; i < 40; i++)
        survival_step(&s, &k_survival, 64.0f, true, false, 1.0f);
    CHECK_EQ_INT(s.health, 10);
    /* No food: one health lost every 4 s, down to 1, never 0. */
    survival_init(&s, 64.0f);
    s.health = 5;
    s.food = 0;
    for (i = 0; i < 4; i++)
        survival_step(&s, &k_survival, 64.0f, true, false, 1.0f);
    CHECK_EQ_INT(s.health, 4);
    for (i = 0; i < 400; i++)
        survival_step(&s, &k_survival, 64.0f, true, false, 1.0f);
    CHECK_EQ_INT(s.health, 1);
    CHECK_EQ_INT(survival_dead(&s), 0);
    /* Food 1 to 17: neither. */
    survival_init(&s, 64.0f);
    s.health = 7;
    s.food = 1;
    for (i = 0; i < 40; i++)
        survival_step(&s, &k_survival, 64.0f, true, false, 1.0f);
    CHECK_EQ_INT(s.health, 7);
    /* Dead: no hunger, no healing. */
    survival_init(&s, 64.0f);
    s.health = 0;
    for (i = 0; i < 400; i++)
        survival_step(&s, &k_survival, 64.0f, true, false, 1.0f);
    CHECK_EQ_INT(s.health, 0);
    CHECK_EQ_INT(s.food, 20);
}

static void test_eat(void)
{
    Survival s;

    survival_init(&s, 64.0f);
    CHECK_EQ_INT(survival_eat(&s, 4), 0); /* full */
    CHECK_EQ_INT(s.food, 20);
    s.food = 10;
    CHECK_EQ_INT(survival_eat(&s, 4), 1);
    CHECK_EQ_INT(s.food, 14);
    s.food = 18;
    CHECK_EQ_INT(survival_eat(&s, 4), 1);
    CHECK_EQ_INT(s.food, 20); /* not past full */
    s.food = 5;
    CHECK_EQ_INT(survival_eat(&s, 0), 0); /* not food */
    CHECK_EQ_INT(s.food, 5);
    s.health = 0;
    CHECK_EQ_INT(survival_eat(&s, 4), 0); /* dead */
    CHECK_EQ_INT(s.food, 5);
}

static void test_respawn(void)
{
    Survival s;

    survival_init(&s, 80.0f);
    fall(&s, &k_survival, 40.0f, false);
    s.food = 3;
    CHECK_EQ_INT(survival_dead(&s), 1);
    survival_respawn(&s, 70.0f);
    CHECK_EQ_INT(s.health, 20);
    CHECK_EQ_INT(s.food, 20);
    CHECK_EQ_INT(survival_dead(&s), 0);
    /* Standing where it respawned hurts nothing, though the death was 40
     * blocks down from a height of 80. */
    CHECK_EQ_INT(survival_step(&s, &k_survival, 70.0f, true, false, 0.0f), 0);
    CHECK_EQ_INT(s.health, 20);
}

void test_survival(void)
{
    test_new();
    test_falls();
    test_hunger();
    test_heal_and_starve();
    test_eat();
    test_respawn();
}
