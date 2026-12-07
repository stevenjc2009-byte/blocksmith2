#include <string.h>

#include "test.h"
#include "test_mech.h"

#include "mech.h"
#include "monster.h"

/* MECH-7: monsters notice noise. A sprinting or mining player is heard
 * farther away than MONSTER_CHASE, a sneaking one only nearer. */

static Creatures s_cs;
static GameRules s_r;

/* Does a ghoul `d` blocks away (same height) start after the player? */
static int chases(float d)
{
    Creature *c = &s_cs.c[0];

    memset(&s_cs, 0, sizeof s_cs);
    c->live = true;
    c->kind = CREATURE_GHOUL;
    c->x = d;
    c->y = 11.0f;
    c->z = 0.5f;
    monsters_hunt(&s_cs, &s_r, true, 0.5f, 11.0f, 0.5f, 0.033f);
    return c->speed > 0.0f;
}

void test_mech_noise(void)
{
    Mech *m = mech_live();
    float base = MONSTER_CHASE;

    gamerules_new(&s_r);
    s_r.mode = GAMEMODE_SURVIVAL;
    mech_init(m);
    CHECK_NEAR(mech_chase_scale(m), 1.0f, 0.0001f);
    CHECK_EQ_INT(chases(base - 1.0f), 1); /* as it was */
    CHECK_EQ_INT(chases(base + 2.0f), 0);
    /* Sprinting: heard from farther. */
    mech_noise(m, true, false);
    CHECK_NEAR(mech_chase_scale(m), MECH_LOUD_SCALE, 0.0001f);
    CHECK_EQ_INT(chases(base + 2.0f), 1);
    CHECK_EQ_INT(chases(base * MECH_LOUD_SCALE + 1.0f), 0);
    mech_noise(m, false, false);
    CHECK_EQ_INT(chases(base + 2.0f), 0);
    /* Sneaking: only from half as far. */
    mech_noise(m, false, true);
    CHECK_NEAR(mech_chase_scale(m), MECH_QUIET_SCALE, 0.0001f);
    CHECK_EQ_INT(chases(base * MECH_QUIET_SCALE - 1.0f), 1);
    CHECK_EQ_INT(chases(base * MECH_QUIET_SCALE + 1.0f), 0);
    /* A block mined: loud for MECH_LOUD_S seconds, then quiet again. */
    mech_noise(m, false, false);
    mech_mined(m);
    CHECK_EQ_INT(chases(base + 2.0f), 1);
    mech_step(m, MECH_LOUD_S - 0.1f);
    CHECK_EQ_INT(chases(base + 2.0f), 1);
    mech_step(m, 0.2f);
    CHECK_EQ_INT(chases(base + 2.0f), 0);
    /* Mining while sneaking is no louder than walking. */
    mech_noise(m, false, true);
    mech_mined(m);
    CHECK_NEAR(mech_chase_scale(m), MECH_LOUD_SCALE * MECH_QUIET_SCALE, 0.0001f);
    CHECK_EQ_INT(chases(base * MECH_LOUD_SCALE * MECH_QUIET_SCALE + 1.0f), 0);
    /* A new world starts quiet. */
    mech_init(m);
    CHECK_NEAR(mech_chase_scale(m), 1.0f, 0.0001f);
}
