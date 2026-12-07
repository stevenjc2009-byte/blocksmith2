#include <string.h>

#include "test.h"
#include "test_mech.h"

#include "break.h"
#include "creature.h"
#include "mech.h"
#include "use.h"

/* MECH-2: work makes hunger run faster. MECH-4: a hit from a fall does more. */

static const GameRules k_surv = {GAMEMODE_SURVIVAL, DEATH_NORMAL};
static const GameRules k_crea = {GAMEMODE_CREATIVE, DEATH_NORMAL};
static World s_w;
static Creatures s_cs;
static Dropped s_d;

static Creature *pig(void)
{
    Creature *c = &s_cs.c[0];

    creatures_init(&s_cs);
    c->live = true;
    c->kind = CREATURE_PIG;
    c->t = -1.0f;
    c->rng = 5u;
    return c;
}

void test_mech_exert(void)
{
    Mech m;
    Survival s;
    Hotbar hb;
    HandBroke br;
    Creature *c;

    /* a frame with nothing going on adds nothing to the hunger clock */
    survival_init(&s, 10.0f);
    mech_init(&m);
    mech_frame(&m, &s, &k_surv, 0.0f, true, false, 1.0f);
    CHECK_NEAR(s.hunger, 0.0, 0.0001);
    /* a jump: leaving the ground rising, once */
    mech_frame(&m, &s, &k_surv, 8.0f, false, false, 0.05f);
    CHECK_NEAR(s.hunger, MECH_JUMP_S, 0.0001);
    mech_frame(&m, &s, &k_surv, 4.0f, false, false, 0.05f); /* still rising: the same jump */
    CHECK_NEAR(s.hunger, MECH_JUMP_S, 0.0001);
    mech_frame(&m, &s, &k_surv, 0.0f, true, false, 0.05f); /* landed */
    mech_frame(&m, &s, &k_surv, -1.0f, false, false, 0.05f); /* stepping off a ledge is no jump */
    CHECK_NEAR(s.hunger, MECH_JUMP_S, 0.0001);
    /* swimming: MECH_SWIM_RATE a second extra, not on land */
    survival_init(&s, 10.0f);
    mech_init(&m);
    mech_frame(&m, &s, &k_surv, 0.0f, false, true, 2.0f);
    CHECK_NEAR(s.hunger, 2.0 * MECH_SWIM_RATE, 0.0001);
    /* a creative world is never hungry */
    survival_init(&s, 10.0f);
    mech_frame(&m, &s, &k_crea, 8.0f, false, true, 2.0f);
    CHECK_NEAR(s.hunger, 0.0, 0.0001);

    /* mining and fighting earn hunger, taken by the next frame */
    test_world_small(&s_w, 1);
    mech_init(mech_live());
    memset(&br, 0, sizeof br);
    br.block = BLOCK_STONE;
    memset(&hb, 0, sizeof hb);
    dropped_init(&s_d);
    survival_init(&s, 10.0f);
    use_mined(&s_d, &s_w, &k_surv, &s, &hb, &br, 0);
    use_mined(&s_d, &s_w, &k_surv, &s, &hb, &br, 0);
    CHECK_NEAR(mech_live()->exert, 2.0 * MECH_MINE_S, 0.0001);
    CHECK_NEAR(mech_live()->loud, MECH_LOUD_S, 0.0001); /* MECH-7: a mined block is heard */
    c = pig();
    use_hit(&s_d, &s_cs, &hb, &k_surv, 0, 1.0f, 0.0f);
    CHECK_NEAR(mech_live()->exert, 2.0 * MECH_MINE_S + MECH_FIGHT_S, 0.0001);
    use_hit(&s_d, &s_cs, &hb, &k_surv, 0, 1.0f, 0.0f); /* the pig is still flashing: no hit, no work */
    CHECK_NEAR(mech_live()->exert, 2.0 * MECH_MINE_S + MECH_FIGHT_S, 0.0001);
    mech_frame(mech_live(), &s, &k_surv, 0.0f, true, false, 0.0f);
    CHECK_NEAR(s.hunger, 2.0 * MECH_MINE_S + MECH_FIGHT_S, 0.0001);
    CHECK_NEAR(mech_live()->exert, 0.0, 0.0001);

    /* MECH-4: falling fast in the air, a hit does MECH_FALL_BONUS half points more */
    mech_init(mech_live());
    c = pig();
    use_hit(&s_d, &s_cs, &hb, &k_surv, 0, 1.0f, 0.0f); /* a hand on the ground: 2 points */
    CHECK_EQ_INT(c->harm, 2);
    CHECK_EQ_INT(c->half, 0);
    mech_frame(mech_live(), &s, &k_surv, -(MECH_FALL_SPEED + 1.0f), false, false, 0.01f);
    CHECK_EQ_INT(mech_live()->falling, 1);
    c = pig();
    use_hit(&s_d, &s_cs, &hb, &k_surv, 0, 1.0f, 0.0f);
    CHECK_EQ_INT(c->harm, 3);
    CHECK_EQ_INT(c->half, 0);
    mech_frame(mech_live(), &s, &k_surv, -(MECH_FALL_SPEED + 1.0f), false, true, 0.01f); /* into water: no */
    CHECK_EQ_INT(mech_live()->falling, 0);
    mech_frame(mech_live(), &s, &k_surv, -(MECH_FALL_SPEED - 1.0f), false, false, 0.01f); /* too slow */
    CHECK_EQ_INT(mech_live()->falling, 0);
    mech_frame(mech_live(), &s, &k_surv, -(MECH_FALL_SPEED + 1.0f), true, false, 0.01f); /* landed */
    CHECK_EQ_INT(mech_live()->falling, 0);
    c = pig();
    use_hit(&s_d, &s_cs, &hb, &k_surv, 0, 1.0f, 0.0f);
    CHECK_EQ_INT(c->harm, 2);
    mech_init(mech_live());
}
