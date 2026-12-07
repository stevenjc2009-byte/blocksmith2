#include "stream.h"
#include "test.h"
#include "vauto.h"

/* IMP-1: the view steps down by itself when frames stay late (vauto.h).
 * Time is in system ticks; a normal frame is 2 refreshes (30 a second), a
 * late one 3 (20 a second). */

#define MIN STREAM_VIEW_MIN
#define NORMAL (2u * FPS_REFRESH_TICKS)
#define LATE (3u * FPS_REFRESH_TICKS)
#define SEC FPS_TICKS_PER_SEC

static uint64_t s_now;

/* Frames of the given length for secs seconds; the number of steps taken. */
static int run(VAuto *v, uint32_t len, double secs, bool loading, int setting)
{
    uint64_t end = s_now + (uint64_t)(secs * SEC);
    int steps = 0;

    while (s_now < end) {
        s_now += len;
        steps += vauto_frame(v, s_now, loading, setting, MIN);
    }
    return steps;
}

static void fresh(VAuto *v)
{
    vauto_init(v);
    s_now = 1000;
    vauto_frame(v, s_now, false, 5, MIN); /* the first frame only starts the clock */
}

static void test_steps_on_late_frames(void)
{
    VAuto v;

    fresh(&v);
    CHECK_EQ_INT(vauto_view(&v, 5, MIN), 5);
    CHECK_EQ_INT(run(&v, LATE, 4.0, false, 5), 0); /* not a whole window yet */
    CHECK_EQ_INT(run(&v, LATE, 1.5, false, 5), 1); /* the window ends: one step */
    CHECK_EQ_INT(vauto_view(&v, 5, MIN), 4);
    fresh(&v);
    CHECK_EQ_INT(run(&v, NORMAL, 30.0, false, 5), 0); /* smooth: never */
    CHECK_EQ_INT(vauto_view(&v, 5, MIN), 5);
}

static void test_loading_and_gaps_do_not_count(void)
{
    VAuto v;

    fresh(&v);
    CHECK_EQ_INT(run(&v, LATE, 30.0, true, 5), 0); /* late while loading: not held against it */
    CHECK_EQ_INT(vauto_view(&v, 5, MIN), 5);
    fresh(&v);
    run(&v, LATE, 4.0, false, 5);
    s_now += SEC; /* the lid shut, or a menu */
    CHECK_EQ_INT(vauto_frame(&v, s_now, false, 5, MIN), 0);
    CHECK_EQ_INT(run(&v, LATE, 4.0, false, 5), 0); /* 4 + 4 s late, but the window began again */
    CHECK_EQ_INT(vauto_view(&v, 5, MIN), 5);
}

static void test_not_enough_evidence(void)
{
    VAuto v;

    fresh(&v);
    CHECK_EQ_INT(run(&v, (uint32_t)(SEC * 2 / 5), 20.0, false, 5), 0); /* 2.5 frames a second: under 30 a window */
    fresh(&v);
    CHECK_EQ_INT(run(&v, LATE, 0.0, false, 5), 0);
    {
        int steps = 0, k;

        for (k = 0; k < 400; k++) { /* half late, half not: not more than half */
            s_now += k & 1 ? LATE : NORMAL;
            steps += vauto_frame(&v, s_now, false, 5, MIN);
        }
        CHECK_EQ_INT(steps, 0);
    }
}

static void test_setting_change_forgets(void)
{
    VAuto v;

    fresh(&v);
    CHECK_EQ_INT(run(&v, LATE, 6.0, false, 5), 1);
    CHECK_EQ_INT(vauto_view(&v, 5, MIN), 4);
    CHECK_EQ_INT(vauto_view(&v, 6, MIN), 6); /* the player moved it: theirs, whole */
    CHECK_EQ_INT(vauto_view(&v, 5, MIN), 5);
}

static void test_limits(void)
{
    VAuto v;
    int steps;

    fresh(&v);
    steps = run(&v, LATE, 120.0, false, 8);
    CHECK_EQ_INT(steps, VAUTO_STEPS_MAX);
    CHECK_EQ_INT(vauto_view(&v, 8, MIN), 8 - VAUTO_STEPS_MAX);
    fresh(&v);
    CHECK_EQ_INT(run(&v, LATE, 120.0, false, 3), 1); /* 3 -> 2, then the floor */
    CHECK_EQ_INT(vauto_view(&v, 3, MIN), MIN);
    fresh(&v);
    CHECK_EQ_INT(run(&v, LATE, 60.0, false, MIN), 0);
    CHECK_EQ_INT(vauto_view(&v, MIN, MIN), MIN);
    fresh(&v);
    CHECK_EQ_INT(vauto_view(&v, 1, MIN), 1); /* a setting under the floor is not raised */
}

static void test_settle(void)
{
    VAuto v;
    uint64_t first = 0, second = 0;

    fresh(&v);
    while (!second && s_now < 1000 + 60 * (uint64_t)SEC) {
        s_now += LATE;
        if (vauto_frame(&v, s_now, false, 8, MIN)) {
            if (!first)
                first = s_now;
            else
                second = s_now;
        }
    }
    CHECK_EQ_INT(first != 0 && second != 0, 1);
    CHECK_EQ_INT(second - first >= VAUTO_SETTLE_TICKS + VAUTO_WINDOW_TICKS - LATE, 1);
}

/* IMP-1 (v0.4.0): after a step down, the view comes back a step at a time
 * once the frames have kept time for VAUTO_RESTORE_WINDOWS windows in a
 * row; never sooner, and a slow spell starts the count again. */
static void test_restores_slowly(void)
{
    VAuto v;
    int raised = 0, k;
    uint64_t from;

    fresh(&v);
    CHECK_EQ_INT(run(&v, LATE, 6.0, false, 5), VAUTO_LOWER);
    CHECK_EQ_INT(vauto_view(&v, 5, MIN), 4);
    from = s_now;
    /* Smooth, but not long enough: still down. */
    CHECK_EQ_INT(run(&v, NORMAL, (VAUTO_SETTLE_TICKS / (double)SEC) +
                                     (VAUTO_RESTORE_WINDOWS - 1) * (VAUTO_WINDOW_TICKS / (double)SEC) - 0.5,
                     false, 5), 0);
    CHECK_EQ_INT(vauto_view(&v, 5, MIN), 4);
    for (k = 0; k < 200000 && !raised; k++) { /* then up again, once */
        s_now += NORMAL;
        raised = vauto_frame(&v, s_now, false, 5, MIN);
    }
    CHECK_EQ_INT(raised, VAUTO_RAISE); /* which way: up */
    CHECK_EQ_INT(vauto_view(&v, 5, MIN), 5);
    CHECK_EQ_INT(s_now - from >= (uint64_t)VAUTO_RESTORE_WINDOWS * VAUTO_WINDOW_TICKS, 1);
    CHECK_EQ_INT(run(&v, NORMAL, 120.0, false, 5), 0); /* never past the setting */
    CHECK_EQ_INT(vauto_view(&v, 5, MIN), 5);
    /* A window of half late frames (not enough to step down) in the smooth
     * run starts the count again. */
    fresh(&v);
    run(&v, LATE, 6.0, false, 5);
    run(&v, NORMAL, (VAUTO_SETTLE_TICKS / (double)SEC) + (VAUTO_RESTORE_WINDOWS - 2) * 5.0, false, 5);
    for (k = 0; k < 400; k++) { /* about 17 s, half late: no step either way */
        s_now += k & 1 ? LATE : NORMAL;
        CHECK_EQ_INT(vauto_frame(&v, s_now, false, 5, MIN), 0);
    }
    CHECK_EQ_INT(run(&v, NORMAL, (VAUTO_RESTORE_WINDOWS - 1) * 5.0, false, 5), 0);
    CHECK_EQ_INT(vauto_view(&v, 5, MIN), 4);
}

/* IMP-1: a place too slow at view 5 and fine at 4 must not flap 5, 4, 5,
 * 4 ...: each raise that fails makes the next wait twice as long (up to
 * VAUTO_RESTORE_MAX windows), so over 20 minutes the view changes only a
 * few times and spends nearly all of it at 4. Never under the floor. */
static void test_no_flap(void)
{
    VAuto v;
    int changes = 0, at5 = 0, frames = 0, r, view;

    fresh(&v);
    while (s_now < 1000 + 20u * 60u * (uint64_t)SEC) {
        view = vauto_view(&v, 5, MIN);
        CHECK_EQ_INT(view >= 4, 1);
        s_now += view >= 5 ? LATE : NORMAL;
        r = vauto_frame(&v, s_now, false, 5, MIN);
        changes += r != 0;
        at5 += view >= 5;
        frames++;
    }
    CHECK_EQ_INT(changes <= 12, 1);
    CHECK_EQ_INT(changes >= 3, 1); /* it did try to come back */
    CHECK_EQ_INT(at5 * 10 < frames, 1); /* under a tenth of the time at the slow view */
    CHECK_EQ_INT(v.need <= VAUTO_RESTORE_MAX, 1);
    CHECK_EQ_INT(v.need > VAUTO_RESTORE_WINDOWS, 1); /* the wait grew */
}

void test_vauto(void)
{
    test_steps_on_late_frames();
    test_loading_and_gaps_do_not_count();
    test_not_enough_evidence();
    test_setting_change_forgets();
    test_limits();
    test_settle();
    test_restores_slowly();
    test_no_flap();
}
