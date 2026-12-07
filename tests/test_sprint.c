#include "sprint.h"
#include "survival.h"
#include "test.h"

/* PLAY-5: sprinting. A double push of the Circle Pad forward runs 1.3 times
 * as fast while the pad is held, only with food above 6, and uses hunger up
 * 3 times as fast. Frames of 1/16 s (exact in binary). */

#define DT 0.0625f

static const GameRules k_surv = { .mode = GAMEMODE_SURVIVAL };
static const GameRules k_crea = { .mode = GAMEMODE_CREATIVE };

/* n frames with the pad at fwd; the last frame's answer. */
static bool frames(Sprint *s, float fwd, int food, bool can, int n)
{
    bool on = false;
    int i;

    for (i = 0; i < n; i++)
        on = sprint_step(s, fwd, food, can, DT);
    return on;
}

static void test_double_tap(void)
{
    Sprint s;

    sprint_init(&s);
    CHECK_EQ_INT(frames(&s, 1.0f, 20, true, 8), 0); /* one push, held: a walk */
    CHECK_EQ_INT(frames(&s, 0.0f, 20, true, 4), 0); /* let go */
    CHECK_EQ_INT(frames(&s, 1.0f, 20, true, 1), 1); /* the second push, 5 frames on: runs */
    CHECK_EQ_INT(frames(&s, 1.0f, 20, true, 40), 1); /* and holds */
    CHECK_EQ_INT(s.on, 1);
}

static void test_window(void)
{
    Sprint s;

    sprint_init(&s); /* 4 idle frames, then the push (5 * 1/16 = 0.3125 s after letting go): inside 0.35 s */
    frames(&s, 1.0f, 20, true, 2);
    frames(&s, 0.0f, 20, true, 1);
    frames(&s, 0.0f, 20, true, 4);
    CHECK_EQ_INT(frames(&s, 1.0f, 20, true, 1), 1);
    sprint_init(&s); /* 5 idle frames, then the push (6 * 1/16 = 0.375 s): too late */
    frames(&s, 1.0f, 20, true, 2);
    frames(&s, 0.0f, 20, true, 1);
    frames(&s, 0.0f, 20, true, 5);
    CHECK_EQ_INT(frames(&s, 1.0f, 20, true, 1), 0);
    CHECK_EQ_INT(frames(&s, 1.0f, 20, true, 20), 0); /* held: still a walk */
    frames(&s, 0.0f, 20, true, 1); /* and now a quick second push after this one counts */
    CHECK_EQ_INT(frames(&s, 1.0f, 20, true, 1), 1);
}

static void test_pad_strength(void)
{
    Sprint s;

    sprint_init(&s); /* a half push is not a tap */
    frames(&s, 0.5f, 20, true, 2);
    frames(&s, 0.0f, 20, true, 1);
    CHECK_EQ_INT(frames(&s, 0.5f, 20, true, 1), 0);
    sprint_init(&s); /* backwards never sprints */
    frames(&s, -1.0f, 20, true, 2);
    frames(&s, 0.0f, 20, true, 1);
    CHECK_EQ_INT(frames(&s, -1.0f, 20, true, 1), 0);
    sprint_init(&s); /* sprinting holds down to a gentle forward push, stops under it */
    frames(&s, 1.0f, 20, true, 2);
    frames(&s, 0.0f, 20, true, 1);
    CHECK_EQ_INT(frames(&s, 1.0f, 20, true, 1), 1);
    CHECK_EQ_INT(frames(&s, 0.4f, 20, true, 4), 1);
    CHECK_EQ_INT(frames(&s, 0.2f, 20, true, 1), 0);
    CHECK_EQ_INT(frames(&s, 0.4f, 20, true, 1), 0); /* a gentle push does not start it again */
}

static void test_food_gate(void)
{
    Sprint s;

    sprint_init(&s); /* food 6: no */
    frames(&s, 1.0f, 6, true, 2);
    frames(&s, 0.0f, 6, true, 1);
    CHECK_EQ_INT(frames(&s, 1.0f, 6, true, 1), 0);
    sprint_init(&s); /* food 7: yes; and it ends the frame food reaches 6 */
    frames(&s, 1.0f, 7, true, 2);
    frames(&s, 0.0f, 7, true, 1);
    CHECK_EQ_INT(frames(&s, 1.0f, 7, true, 1), 1);
    CHECK_EQ_INT(frames(&s, 1.0f, 6, true, 1), 0);
    CHECK_EQ_INT(frames(&s, 1.0f, 20, true, 3), 0); /* pad still held: food back is not a new tap */
}

static void test_cannot(void)
{
    Sprint s;

    sprint_init(&s); /* sneaking, swimming, riding: a run stops */
    frames(&s, 1.0f, 20, true, 2);
    frames(&s, 0.0f, 20, true, 1);
    CHECK_EQ_INT(frames(&s, 1.0f, 20, true, 1), 1);
    CHECK_EQ_INT(frames(&s, 1.0f, 20, false, 1), 0);
    CHECK_EQ_INT(frames(&s, 1.0f, 20, true, 3), 0);
    sprint_init(&s); /* and a tap made while it could not does not count for the second */
    frames(&s, 1.0f, 20, false, 2);
    frames(&s, 0.0f, 20, false, 1);
    CHECK_EQ_INT(frames(&s, 1.0f, 20, true, 1), 0);
}

static void test_apply(void)
{
    Sprint s;
    Survival sv;
    float vx = 3.0f, vz = -4.0f;

    survival_init(&sv, 64.0f);
    sprint_init(&s);
    CHECK_EQ_INT(sprint_apply(&s, &sv, &k_surv, 1.0f, true, DT, &vx, &vz), 0); /* a walk: untouched */
    CHECK_NEAR(vx, 3.0f, 0.0001f);
    CHECK_NEAR(vz, -4.0f, 0.0001f);
    sprint_apply(&s, &sv, &k_surv, 0.0f, true, DT, &vx, &vz);
    CHECK_EQ_INT(sprint_apply(&s, &sv, &k_surv, 1.0f, true, DT, &vx, &vz), 1);
    CHECK_NEAR(vx, 3.0f * SPRINT_SCALE, 0.0001f); /* both ways, so the heading is kept */
    CHECK_NEAR(vz, -4.0f * SPRINT_SCALE, 0.0001f);
    CHECK_NEAR(SPRINT_SCALE, 1.3f, 0.0001f);
    vx = vz = 0.0f; /* standing: still nothing to scale */
    sprint_apply(&s, &sv, &k_surv, 1.0f, true, DT, &vx, &vz);
    CHECK_NEAR(vx, 0.0f, 0.0001f);
}

/* Sprinting for secs, hunger running as survival_step() does it. */
static void run(Survival *sv, const GameRules *r, float secs)
{
    Sprint s;
    float vx, vz;
    int i, n = (int)(secs / DT + 0.5f);

    sprint_init(&s);
    sprint_apply(&s, sv, r, 1.0f, true, DT, &vx, &vz);
    sprint_apply(&s, sv, r, 0.0f, true, DT, &vx, &vz);
    for (i = 0; i < n; i++) {
        vx = 1.0f;
        vz = 0.0f;
        sprint_apply(&s, sv, r, 1.0f, true, DT, &vx, &vz);
        survival_step(sv, r, 64.0f, true, false, DT);
    }
}

static void test_hunger(void)
{
    Survival sv, walk;
    int i;

    survival_init(&sv, 64.0f);
    run(&sv, &k_surv, 20.0f); /* 20 s at 3 times: 60 s of hunger, one food */
    CHECK_EQ_INT(sv.food, SURVIVAL_MAX - 1);
    survival_init(&walk, 64.0f); /* 20 s walking: a third of that, none yet */
    for (i = 0; i < 320; i++)
        survival_step(&walk, &k_surv, 64.0f, true, false, DT);
    CHECK_EQ_INT(walk.food, SURVIVAL_MAX);
    survival_init(&sv, 64.0f); /* a creative world is never hungry, but still runs */
    run(&sv, &k_crea, 60.0f);
    CHECK_EQ_INT(sv.food, SURVIVAL_MAX);
    survival_init(&sv, 64.0f); /* the dead tire no further */
    sv.health = 0;
    survival_tire(&sv, &k_surv, 600.0f);
    CHECK_EQ_INT(sv.food, SURVIVAL_MAX);
}

void test_sprint(void)
{
    test_double_tap();
    test_window();
    test_pad_strength();
    test_food_gate();
    test_cannot();
    test_apply();
    test_hunger();
}
