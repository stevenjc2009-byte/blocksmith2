#include <math.h>
#include <string.h>

#include "test.h"
#include "test_mech.h"

#include "mech.h"
#include "monster.h"
#include "pet.h"

/* MECH-29: a tamed cat scares monsters near it (they run from it and do not
 * hit); a wolf biting what hit its owner was already there (pets_step). */

static Creatures s_cs;
static GameRules s_r;

static void cat_at(int slot, float x, bool tamed)
{
    Creature *c = &s_cs.c[slot];

    c->live = true;
    c->kind = CREATURE_CAT;
    c->x = x;
    c->y = 11.0f;
    c->z = 0.5f;
    c->pet = tamed ? CREATURE_PET_TAMED : 0;
}

static void ghoul_at(float x)
{
    Creature *c = &s_cs.c[0];

    c->live = true;
    c->kind = CREATURE_GHOUL;
    c->x = x;
    c->y = 11.0f;
    c->z = 0.5f;
}

/* One hunt step with the player at x = px; the half hearts the ghoul dealt. */
static int hunt(float px)
{
    return monsters_hunt(&s_cs, &s_r, true, px, 11.0f, 0.5f, 0.033f);
}

void test_mech_pets(void)
{
    Creature *g = &s_cs.c[0];
    float ax = 0.0f, az = 0.0f;

    gamerules_new(&s_r);
    s_r.mode = GAMEMODE_SURVIVAL;
    mech_init(mech_live());
    memset(&s_cs, 0, sizeof s_cs);
    ghoul_at(1.0f);
    CHECK_EQ_INT(hunt(0.5f), MONSTER_GHOUL_HIT); /* no cat: it hits */
    /* A tamed cat beside it: no hit, it walks off, away from the cat. */
    memset(&s_cs, 0, sizeof s_cs);
    ghoul_at(1.0f);
    cat_at(1, 1.0f + PET_CAT_SCARE - 0.5f, true); /* nearly at the edge of its range */
    CHECK_EQ_INT(hunt(0.5f), 0);
    CHECK_EQ_INT(g->walking, 1);
    CHECK_EQ_INT(cosf(g->aim) < 0.0f, 1); /* the cat is east: it goes west */
    /* Even a sitting cat; but not one too far, nor a wild one. */
    s_cs.c[1].pet |= CREATURE_PET_SITTING;
    g->strike = 0.0f;
    CHECK_EQ_INT(hunt(0.5f), 0);
    memset(&s_cs, 0, sizeof s_cs);
    ghoul_at(1.0f);
    cat_at(1, 1.0f + PET_CAT_SCARE + 1.0f, true);
    CHECK_EQ_INT(hunt(0.5f), MONSTER_GHOUL_HIT);
    memset(&s_cs, 0, sizeof s_cs);
    ghoul_at(1.0f);
    cat_at(1, 2.0f, false);
    CHECK_EQ_INT(hunt(0.5f), MONSTER_GHOUL_HIT);
    /* A wolf does not scare them. */
    cat_at(1, 2.0f, true);
    s_cs.c[1].kind = CREATURE_WOLF;
    g->strike = 0.0f;
    CHECK_EQ_INT(hunt(0.5f), MONSTER_GHOUL_HIT);
    /* The lookup itself. */
    memset(&s_cs, 0, sizeof s_cs);
    cat_at(2, 10.0f, true);
    CHECK_EQ_INT(pet_cat_scares(&s_cs, 13.0f, 0.5f, &ax, &az), 1);
    CHECK_NEAR(ax, 3.0f, 0.001f);
    CHECK_NEAR(az, 0.0f, 0.001f);
    cat_at(1, 12.0f, true); /* a nearer one, earlier in the list: it is the one */
    CHECK_EQ_INT(pet_cat_scares(&s_cs, 13.0f, 0.5f, &ax, &az), 1);
    CHECK_NEAR(ax, 1.0f, 0.001f);
    s_cs.c[1].live = false; /* a dead one is no one */
    CHECK_EQ_INT(pet_cat_scares(&s_cs, 13.0f, 0.5f, &ax, &az), 1);
    CHECK_NEAR(ax, 3.0f, 0.001f);
    CHECK_EQ_INT(pet_cat_scares(&s_cs, 10.0f + PET_CAT_SCARE + 0.5f, 0.5f, &ax, &az), 0);
    s_cs.c[2].live = false;
    CHECK_EQ_INT(pet_cat_scares(&s_cs, 13.0f, 0.5f, &ax, &az), 0);
}
