#include <stdbool.h>
#include <stdint.h>

#include "lightning.h"
#include "sfx.h"
#include "test.h"

/* LIGHT-5 (lightning.h). */

#define DT 0.05f

/* Flashes in `secs` of weather `strength`, `outside`; the gaps between them
 * (from the start to the first, then flash to flash) in *lo .. *hi. */
static int flashes(uint32_t seed, float strength, bool outside, float secs, float *lo, float *hi)
{
    Lightning l;
    float t, since = 0.0f;
    int n = 0;

    lightning_init(&l, seed);
    *lo = 1e9f;
    *hi = 0.0f;
    for (t = 0.0f; t < secs; t += DT) {
        float was = l.flash;

        lightning_step(&l, strength, outside, DT);
        since += DT;
        if (l.flash > was) {
            n++;
            *lo = since < *lo ? since : *lo;
            *hi = since > *hi ? since : *hi;
            since = 0.0f;
        }
    }
    return n;
}

static void when(void)
{
    float lo, hi;
    int seed, bad = 0, total = 0;

    CHECK_EQ_INT(flashes(7, 0.79f, true, 2000.0f, &lo, &hi), 0); /* rain, no storm */
    CHECK_EQ_INT(flashes(7, 0.0f, true, 2000.0f, &lo, &hi), 0);
    CHECK_EQ_INT(flashes(7, 1.0f, false, 2000.0f, &lo, &hi), 0); /* the underworld */
    for (seed = 1; seed <= 20; seed++) { /* many seeds, not one */
        int n = flashes((uint32_t)seed, LIGHTNING_RAIN, true, 900.0f, &lo, &hi);

        total += n;
        bad += !(n >= (int)(900.0f / LIGHTNING_WAIT_MAX) - 1 && n <= (int)(900.0f / LIGHTNING_WAIT_MIN) + 1);
        bad += !(lo >= LIGHTNING_WAIT_MIN - DT && hi <= LIGHTNING_WAIT_MAX + DT);
    }
    CHECK_EQ_INT(bad, 0);
    CHECK_EQ_INT(total > 20 * 20 && total < 20 * 60, 1); /* about one in 30 s, so ~30 in 900 s */
}

static void fade(void)
{
    Lightning l;
    float last = 2.0f;
    int i, bad = 0;

    lightning_init(&l, 3);
    CHECK_NEAR(lightning_level(&l), 0.0f, 1e-6f);
    while (l.flash <= 0.0f)
        lightning_step(&l, 1.0f, true, DT);
    CHECK_EQ_INT(lightning_level(&l) > 0.99f, 1); /* brightest at once */
    for (i = 0; i < (int)(LIGHTNING_FLASH / DT) + 2; i++) {
        float now = lightning_level(&l);

        bad += !(now < last || now == 0.0f); /* only fades */
        last = now;
        lightning_step(&l, 1.0f, true, DT);
    }
    CHECK_EQ_INT(bad, 0);
    CHECK_NEAR(lightning_level(&l), 0.0f, 1e-6f); /* gone after LIGHTNING_FLASH */
}

static void thunder(void)
{
    Lightning l;
    float t = 0.0f, flashed = -1.0f, out_t;
    int seed, dues = 0, bad = 0, n = 0;

    for (seed = 1; seed <= 20; seed++) {
        lightning_init(&l, (uint32_t)seed);
        for (t = 0.0f; t < 300.0f; t += DT) {
            float was = l.flash;

            if (lightning_step(&l, 1.0f, true, DT)) {
                dues++;
                bad += !(t - flashed >= LIGHTNING_THUNDER_MIN - DT && t - flashed <= LIGHTNING_THUNDER_MAX + DT);
            }
            if (l.flash > was) {
                flashed = t;
                n++;
            }
        }
        dues += l.thunder >= 0.0f; /* one still on its way at the end */
    }
    CHECK_EQ_INT(bad, 0);
    CHECK_EQ_INT(dues, n); /* one thunder a flash */
    CHECK_EQ_INT(n > 0, 1);
    /* The storm ends just after a flash: its thunder still comes. */
    lightning_init(&l, 5);
    while (l.flash <= 0.0f)
        lightning_step(&l, 1.0f, true, DT);
    for (out_t = 0.0f, dues = 0; out_t < 5.0f; out_t += DT)
        dues += lightning_step(&l, 0.0f, true, DT);
    CHECK_EQ_INT(dues, 1);
    CHECK_NEAR(lightning_level(&l), 0.0f, 1e-6f);
}

static void lift(void)
{
    uint32_t c = 0x204080FFu, up = lightning_lift_rgba(c, 1.0f);

    CHECK_NEAR(lightning_lift(0.3f, 0.0f), 0.3f, 1e-6f); /* no flash: unchanged */
    CHECK_EQ_INT(lightning_lift(0.3f, 0.5f) > 0.3f, 1);             /* up, never down */
    CHECK_EQ_INT(lightning_lift(0.3f, 1.0f) > lightning_lift(0.3f, 0.5f), 1);
    CHECK_EQ_INT(lightning_lift(0.3f, 1.0f) < 1.0f, 1);             /* towards white, not to */
    CHECK_NEAR(lightning_lift(1.0f, 1.0f), 1.0f, 1e-6f);
    CHECK_NEAR(lightning_lift(0.0f, 1.0f), LIGHTNING_LIFT, 1e-6f);
    CHECK_EQ_INT((int)lightning_lift_rgba(c, 0.0f), (int)c);
    CHECK_EQ_INT((int)(up & 0xFFu), 0xFF); /* the alpha kept */
    CHECK_EQ_INT((up >> 24) > (c >> 24), 1);
    CHECK_EQ_INT(((up >> 16) & 0xFFu) > ((c >> 16) & 0xFFu), 1);
    CHECK_EQ_INT(((up >> 8) & 0xFFu) > ((c >> 8) & 0xFFu), 1);
}

/* Its thunder: the longest, most of a second (sfx.c). */
static void rumble(void)
{
    int id, longest = 0;

    for (id = 0; id < SFX_COUNT; id++)
        longest += sfx_length(id) > sfx_length(SFX_THUNDER);
    CHECK_EQ_INT(longest, 0);
    CHECK_EQ_INT(sfx_length(SFX_THUNDER) > SFX_RATE * 6 / 10, 1);
}

void test_lightning(void)
{
    when();
    fade();
    thunder();
    lift();
    rumble();
}
