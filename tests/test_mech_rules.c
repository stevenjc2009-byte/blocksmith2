#include "test.h"
#include "test_mech.h"

#include <string.h>

#include "mech.h"
#include "mech_rules.h"
#include "monster.h"
#include "survival.h"

/* MECH-1 difficulty and MECH-27 game rules: what each does to a monster's
 * hit, the monster count, hunger, the weather and the day (mech_rules.c). */

static World s_w;
static Creatures s_cs;
static Monsters s_m;
static GameRules s_r;

#define NIGHT 0.35f

static void floor_world(void)
{
    int x, z;

    test_world_cleared(&s_w);
    for (z = SMALL_MIN * CHUNK_SIZE; z < (SMALL_MIN + SMALL_CHUNKS) * CHUNK_SIZE; z++)
        for (x = SMALL_MIN * CHUNK_SIZE; x < (SMALL_MIN + SMALL_CHUNKS) * CHUNK_SIZE; x++)
            world_set(&s_w, x, 10, z, BLOCK_STONE);
    creatures_init(&s_cs);
    monsters_init(&s_m, 7u);
    gamerules_new(&s_r);
    s_r.mode = GAMEMODE_SURVIVAL;
}

/* The most monsters about after 600 tries at night. */
static int most_about(void)
{
    int k, most = 0;

    for (k = 0; k < 600; k++) {
        monsters_step(&s_m, &s_cs, &s_w, &s_r, 0.5f, 11.0f, 0.5f, NIGHT, MONSTER_TRY_EVERY);
        if (monsters_live(&s_cs) > most)
            most = monsters_live(&s_cs);
    }
    return most;
}

/* One hit by a ghoul (3 half hearts) and one by a crawler (2), each on its own. */
static int hit_by(int kind)
{
    Creature *c = &s_cs.c[0];

    memset(&s_cs, 0, sizeof s_cs);
    c->live = true;
    c->kind = kind;
    c->x = 0.5f;
    c->y = 11.0f;
    c->z = 0.5f;
    return monsters_hunt(&s_cs, &s_r, true, 0.5f, 11.0f, 0.5f, 0.033f);
}

static void test_hits_and_count(void)
{
    mech_rules_reset();
    floor_world();
    CHECK_EQ_INT(hit_by(CREATURE_GHOUL), MONSTER_GHOUL_HIT); /* NORMAL: as it was */
    CHECK_EQ_INT(hit_by(CREATURE_CRAWLER), MONSTER_CRAWLER_HIT);
    mech_set_diff(MECH_EASY);
    CHECK_EQ_INT(hit_by(CREATURE_GHOUL), 2); /* 3 half hearts halved, up */
    CHECK_EQ_INT(hit_by(CREATURE_CRAWLER), 1);
    mech_set_diff(MECH_HARD);
    CHECK_EQ_INT(hit_by(CREATURE_GHOUL), 5); /* 3 and half again, up */
    CHECK_EQ_INT(hit_by(CREATURE_CRAWLER), 3);
    mech_set_diff(MECH_PEACEFUL);
    CHECK_EQ_INT(hit_by(CREATURE_GHOUL), 0);
    mech_set_diff(MECH_NORMAL);
    mech_rule_set(MECH_RULE_MONSTERS, false); /* the rule off: the same as PEACEFUL */
    CHECK_EQ_INT(hit_by(CREATURE_GHOUL), 0);
    mech_rules_reset();
    CHECK_EQ_INT(mech_scale_hit(0), 0);
    CHECK_EQ_INT(mech_scale_hit(1), 1); /* NORMAL */

    floor_world(); /* how many there get to be */
    CHECK_EQ_INT(most_about(), MONSTER_MAX);
    mech_set_diff(MECH_EASY);
    floor_world();
    CHECK_EQ_INT(most_about(), MONSTER_MAX / 2); /* half as many */
    mech_set_diff(MECH_HARD);
    floor_world();
    CHECK_EQ_INT(most_about(), MONSTER_MAX);
    mech_set_diff(MECH_PEACEFUL); /* none made, and the ones about go at the next step */
    floor_world();
    CHECK_EQ_INT(most_about(), 0);
    mech_rules_reset();
    floor_world();
    CHECK_EQ_INT(most_about() > 0, 1);
    mech_rule_set(MECH_RULE_MONSTERS, false);
    monsters_step(&s_m, &s_cs, &s_w, &s_r, 0.5f, 11.0f, 0.5f, NIGHT, MONSTER_TRY_EVERY);
    CHECK_EQ_INT(monsters_live(&s_cs), 0);
    CHECK_EQ_INT(most_about(), 0);
    mech_rules_reset();
}

static void test_hunger_weather_time(void)
{
    Mech m;
    Survival a, b;
    GameRules r = { GAMEMODE_SURVIVAL, DEATH_NORMAL };
    Weather w;
    int i;

    mech_rules_reset();
    survival_init(&a, 10.0f);
    survival_init(&b, 10.0f);
    mech_init(&m);
    for (i = 0; i < 100; i++)
        mech_frame(&m, &a, &r, 0.0f, true, false, 0.1f);
    mech_set_diff(MECH_HARD);
    for (i = 0; i < 100; i++)
        mech_frame(&m, &b, &r, 0.0f, true, false, 0.1f);
    CHECK_NEAR(a.hunger, 0.0, 0.0001); /* NORMAL: nothing added (idle hunger is survival_step's) */
    CHECK_NEAR(b.hunger, 5.0, 0.01); /* HARD: half a second more every second, 10 s */
    CHECK_NEAR(mech_hunger_extra(), 0.5, 0.0001);
    mech_set_diff(MECH_EASY);
    CHECK_NEAR(mech_hunger_extra(), 0.0, 0.0001);

    mech_rules_reset();
    CHECK_NEAR(mech_time(0.25f), 0.25, 0.0001);
    mech_rule_set(MECH_RULE_DAYCYCLE, false);
    CHECK_NEAR(mech_time(0.25f), 0.0, 0.0001); /* the day stands still */
    mech_rules_reset();
    weather_init(&w, 3u);
    w.raining = true;
    w.strength = 1.0f;
    mech_weather(&w, 0.01f);
    CHECK_EQ_INT(w.raining, 1); /* WEATHER on: it goes as it did */
    mech_rule_set(MECH_RULE_WEATHER, false);
    mech_weather(&w, 0.01f);
    CHECK_EQ_INT(w.raining, 0); /* off: dry at once */
    CHECK_NEAR(w.strength, 0.0, 0.0001);
    mech_rules_reset();
}

static void test_words_and_steps(void)
{
    char code[4];
    int i;

    mech_rules_reset();
    CHECK_EQ_INT(mech_diff(), MECH_NORMAL);
    mech_diff_next();
    CHECK_EQ_INT(mech_diff(), MECH_HARD);
    mech_diff_next(); /* round to the start */
    CHECK_EQ_INT(mech_diff(), MECH_PEACEFUL);
    mech_set_diff((MechDiff)9); /* out of range: ignored */
    CHECK_EQ_INT(mech_diff(), MECH_PEACEFUL);
    CHECK_EQ_INT(strcmp(mech_diff_word(MECH_EASY), "EASY"), 0);
    CHECK_EQ_INT(mech_diff_parse("hard") == MECH_HARD && mech_diff_parse("peaceful") == MECH_PEACEFUL &&
                     mech_diff_parse("easy") == MECH_EASY && mech_diff_parse("???") == MECH_NORMAL, 1);
    mech_rules_reset();
    mech_rules_code(code);
    CHECK_EQ_INT(strcmp(code, "MWD"), 0);
    for (i = 0; i < 8; i++) /* eight sets, then round */
        mech_rules_next();
    CHECK_EQ_INT(mech_rules_off(), 0);
    mech_rules_next();
    mech_rules_code(code);
    CHECK_EQ_INT(strcmp(code, "-WD"), 0);
    mech_set_rules_off(0xFF); /* only the three bits mean anything */
    CHECK_EQ_INT(mech_rules_off(), MECH_RULES_ALL);
    /* server.cfg's words */
    CHECK_EQ_INT(mech_rule_cfg(0, "weather", "off"), MECH_RULE_WEATHER);
    CHECK_EQ_INT(mech_rule_cfg(MECH_RULES_ALL, "weather", "on"), MECH_RULE_MONSTERS | MECH_RULE_DAYCYCLE);
    CHECK_EQ_INT(mech_rule_cfg(MECH_RULE_MONSTERS, "x", "off"), MECH_RULE_MONSTERS);
    mech_rules_reset();
}

static void test_settle(void)
{
    GameRules r = { GAMEMODE_SURVIVAL, DEATH_KEEP_ITEMS };

    /* A survival world keeps what the screen set; creative (switched to after setting them) has none. */
    mech_rules_reset();
    mech_set_diff(MECH_HARD);
    mech_set_rules_off(MECH_RULE_WEATHER);
    mech_rules_settle(&r);
    CHECK_EQ_INT(mech_diff(), MECH_HARD);
    CHECK_EQ_INT(mech_rules_off(), MECH_RULE_WEATHER);
    CHECK_EQ_INT(r.death, DEATH_KEEP_ITEMS);
    r.mode = GAMEMODE_CREATIVE;
    mech_rules_settle(&r);
    CHECK_EQ_INT(mech_diff(), MECH_NORMAL);
    CHECK_EQ_INT(mech_rules_off(), 0);
    CHECK_EQ_INT(r.death, DEATH_NORMAL); /* gamerules_settle() still done */
    mech_rules_reset();
}

void test_mech_rules(void)
{
    test_settle();
    test_hits_and_count();
    test_hunger_weather_time();
    test_words_and_steps();
}
