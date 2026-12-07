#include "test.h"
#include "test_mech.h"

#include "mech.h"
#include "use.h"

/* MECH-30: a short window of no damage after a hit, and five seconds of
 * safety after a respawn. */

static const GameRules k_surv = {GAMEMODE_SURVIVAL, DEATH_NORMAL};
static const GameRules k_crea = {GAMEMODE_CREATIVE, DEATH_NORMAL};

void test_mech_grace(void)
{
    Mech m;
    Survival s;
    Hotbar hb;
    Bag bag;
    int i;

    survival_init(&s, 10.0f);
    mech_init(&m);
    CHECK_EQ_INT(mech_hit(&m, &s, &k_surv, 4), 4); /* the first hit lands */
    CHECK_EQ_INT(s.health, SURVIVAL_MAX - 4);
    CHECK_EQ_INT(mech_hit(&m, &s, &k_surv, 4), 0); /* the second, at once, does not */
    CHECK_EQ_INT(s.health, SURVIVAL_MAX - 4);
    mech_step(&m, MECH_GRACE_S - 0.1f);
    CHECK_EQ_INT(mech_hit(&m, &s, &k_surv, 4), 0); /* still inside it */
    mech_step(&m, 0.2f);
    CHECK_EQ_INT(mech_hit(&m, &s, &k_surv, 3), 3); /* past it: lands again */
    CHECK_EQ_INT(s.health, SURVIVAL_MAX - 7);
    CHECK_EQ_INT(survival_hurt(&s, &k_surv, 1), 1); /* a fall or lava is not a hit: no window */
    CHECK_EQ_INT(mech_hit(&m, &s, &k_surv, 0), 0); /* nothing is no hit: starts no window */
    mech_step(&m, 1.0f);
    CHECK_EQ_INT(mech_hit(&m, &s, &k_surv, 2), 2);

    survival_init(&s, 10.0f); /* a creative world: nothing taken, no window started */
    mech_init(&m);
    CHECK_EQ_INT(mech_hit(&m, &s, &k_crea, 4), 0);
    CHECK_NEAR(m.grace, 0.0, 0.0001);

    /* respawn protection: use_respawn() starts it, five seconds, hits only */
    survival_init(&s, 10.0f);
    mech_init(&m);
    *mech_live() = m;
    hotbar_init(&hb);
    bag_init(&bag);
    s.health = 0;
    use_respawn(&hb, &bag, &s, &k_surv, 10.0f);
    CHECK_EQ_INT(s.health, SURVIVAL_MAX);
    CHECK_EQ_INT(mech_hit(mech_live(), &s, &k_surv, 6), 0);
    CHECK_EQ_INT(s.health, SURVIVAL_MAX);
    for (i = 0; i < 49; i++) { /* 4.9 s: still safe */
        mech_step(mech_live(), 0.1f);
        survival_hurt(&s, &k_surv, 0);
    }
    CHECK_EQ_INT(mech_hit(mech_live(), &s, &k_surv, 6), 0);
    mech_step(mech_live(), 0.2f);
    CHECK_EQ_INT(mech_hit(mech_live(), &s, &k_surv, 6), 6); /* 5.1 s: a hit lands */
    mech_init(mech_live());
}
