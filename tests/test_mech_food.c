#include "test.h"
#include "test_mech.h"

#include "mech.h"
#include "use.h"

/* MECH-13: the same food again fills less, a mix gives a bonus. MECH-14:
 * raw chicken sometimes makes the hunger run fast. */

static const GameRules k_surv = {GAMEMODE_SURVIVAL, DEATH_NORMAL};

static void eat_one(Hotbar *hb, Survival *s, int id)
{
    hotbar_init(hb);
    hb->block[0] = (uint16_t)id;
    hb->count[0] = 1;
    hb->chosen = 0;
    s->food = 0;
    use_food(hb, s, &k_surv);
}

void test_mech_food(void)
{
    Mech m;
    Survival s;
    Hotbar hb;
    int i, sick = 0, sick_cooked = 0;

    mech_init(&m);
    CHECK_EQ_INT(mech_food(&m, ITEM_BREAD, 5), 5); /* nothing eaten yet */
    mech_ate(&m, ITEM_BREAD);
    CHECK_EQ_INT(mech_food(&m, ITEM_BREAD, 5), 4); /* again at once: a point less */
    mech_ate(&m, ITEM_BREAD);
    CHECK_EQ_INT(mech_food(&m, ITEM_BREAD, 5), 3); /* twice among the last: two less */
    CHECK_EQ_INT(mech_food(&m, ITEM_APPLE, 4), 4); /* another food is full: no bonus on a short history */
    mech_ate(&m, ITEM_BREAD);
    CHECK_EQ_INT(mech_food(&m, ITEM_BREAD, 2), 1); /* never under one point */
    CHECK_EQ_INT(mech_food(&m, ITEM_APPLE, 4), 4); /* three of the same are not a mix: no bonus */

    mech_init(&m);
    mech_ate(&m, ITEM_BREAD);
    mech_ate(&m, ITEM_APPLE);
    mech_ate(&m, ITEM_COOKED_PORK);
    CHECK_EQ_INT(mech_food(&m, ITEM_COOKED_FISH, 5), 6); /* a mix of four: a point more */
    CHECK_EQ_INT(mech_food(&m, ITEM_APPLE, 4), 3); /* but an apple is among the last three */
    mech_ate(&m, ITEM_COOKED_FISH);
    CHECK_EQ_INT(mech_food(&m, ITEM_BREAD, 5), 6); /* bread has slipped out of the last three */

    /* through use_food(): the bar gets the changed points, only when it ate */
    survival_init(&s, 10.0f);
    mech_init(mech_live());
    eat_one(&hb, &s, ITEM_BREAD);
    CHECK_EQ_INT(s.food, 5);
    eat_one(&hb, &s, ITEM_BREAD);
    CHECK_EQ_INT(s.food, 4);
    survival_init(&s, 10.0f); /* a full bar eats nothing, and remembers nothing */
    mech_init(mech_live());
    hotbar_init(&hb);
    hb.block[0] = ITEM_BREAD;
    hb.count[0] = 1;
    use_food(&hb, &s, &k_surv);
    CHECK_EQ_INT(mech_live()->recent[0], 0);

    /* MECH-14: raw chicken only, about MECH_RAW_CHANCE in 100 */
    mech_init(&m);
    for (i = 0; i < 1000; i++) {
        m.sick = 0.0f;
        mech_ate(&m, ITEM_RAW_CHICKEN);
        if (m.sick > 0.0f)
            sick++;
        m.sick = 0.0f;
        mech_ate(&m, ITEM_COOKED_CHICKEN);
        mech_ate(&m, ITEM_RAW_PORK);
        mech_ate(&m, ITEM_RAW_FISH);
        if (m.sick > 0.0f)
            sick_cooked++;
    }
    CHECK_EQ_INT(sick > 300 && sick < 500, 1);
    CHECK_EQ_INT(sick_cooked, 0);
    CHECK_EQ_INT(mech_raw(ITEM_RAW_CHICKEN), 1);
    CHECK_EQ_INT(mech_raw(ITEM_COOKED_CHICKEN), 0);

    /* sick: the hunger clock runs MECH_SICK_RATE times faster than normal, for MECH_SICK_S */
    survival_init(&s, 10.0f);
    mech_init(&m);
    m.sick = MECH_SICK_S;
    mech_frame(&m, &s, &k_surv, 0.0f, true, false, 1.0f);
    CHECK_NEAR(s.hunger, MECH_SICK_RATE, 0.001);
    for (i = 0; i < 40; i++)
        mech_frame(&m, &s, &k_surv, 0.0f, true, false, 1.0f);
    CHECK_NEAR(m.sick, 0.0, 0.0001);
    CHECK_EQ_INT(SURVIVAL_MAX - s.food, 2); /* 30 s at 4x = 120 s of clock = 2 points; none after */
}
