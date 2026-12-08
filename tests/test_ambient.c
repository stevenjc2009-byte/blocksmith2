#include <stdlib.h>
#include <string.h>

#include "ambient.h"
#include "light_sky.h"
#include "sfx.h"
#include "test.h"

/* FEAT-9: sounds of the place (ambient.h) and their clips (sfx.h). */

#define NOON 0.25f     /* 12:00 (sky.h, item_clock.h) */
#define MIDNIGHT 0.75f /* 00:00 */
#define DUSK 0.5f      /* 18:00 */

static int16_t s_clip[SFX_RATE];

/* How often each sound in n picks; -1 (nothing) at [SFX_COUNT]. */
static void picks(int sky, float daytime, float rain, bool over, int n, int count[SFX_COUNT + 1])
{
    Ambient a;
    float vol;
    int i, id;

    memset(&a, 0, sizeof a);
    memset(count, 0, (SFX_COUNT + 1) * sizeof count[0]);
    for (i = 0; i < n; i++) {
        vol = -1.0f;
        id = ambient_pick(&a, sky, daytime, rain, over, &vol);
        count[id < 0 ? SFX_COUNT : id]++;
        if (id >= 0 && !(vol > 0.0f && vol <= 1.0f))
            count[SFX_COUNT] += 1000000; /* a sound with no volume: shows as a fail */
    }
}

static void test_which(void)
{
    int c[SFX_COUNT + 1];

    picks(2, NOON, 0.0f, true, 200, c); /* shut in: drips, day or night */
    CHECK_EQ_INT(c[SFX_DRIP], 200);
    picks(0, MIDNIGHT, 1.0f, true, 200, c);
    CHECK_EQ_INT(c[SFX_DRIP], 200);
    picks(AMBIENT_OPEN - 1, NOON, 0.0f, true, 200, c); /* under a roof: quiet */
    CHECK_EQ_INT(c[SFX_COUNT], 200);
    picks(LIGHT_SKY, NOON, 0.0f, true, 400, c); /* out by day: birds, the wind now and then */
    CHECK_EQ_INT(c[SFX_BIRD] + c[SFX_WIND], 400);
    CHECK_EQ_INT(c[SFX_BIRD] > 250 && c[SFX_WIND] > 50, 1);
    picks(AMBIENT_OPEN, MIDNIGHT, 0.0f, true, 400, c); /* out at night: crickets */
    CHECK_EQ_INT(c[SFX_CRICKET] + c[SFX_WIND], 400);
    CHECK_EQ_INT(c[SFX_CRICKET] > 250, 1);
    picks(LIGHT_SKY, DUSK, 0.0f, true, 100, c); /* dusk: the wind */
    CHECK_EQ_INT(c[SFX_WIND], 100);
    picks(LIGHT_SKY, NOON, AMBIENT_RAIN, true, 100, c); /* rain: the wind, no birds */
    CHECK_EQ_INT(c[SFX_WIND], 100);
    picks(LIGHT_SKY, MIDNIGHT, 0.9f, true, 100, c);
    CHECK_EQ_INT(c[SFX_WIND], 100);
    picks(0, NOON, 0.0f, false, 100, c); /* the underworld: none of these */
    CHECK_EQ_INT(c[SFX_COUNT], 100);
    picks(LIGHT_SKY, NOON, 0.0f, false, 100, c);
    CHECK_EQ_INT(c[SFX_COUNT], 100);
}

/* A listen every AMBIENT_MIN .. AMBIENT_MAX seconds, from a zeroed Ambient. */
static void test_due(void)
{
    Ambient a;
    int i, n = 0, last = 0, short_gap = 0, long_gap = 0;

    memset(&a, 0, sizeof a);
    CHECK_EQ_INT(ambient_due(&a, 0.0f), 1); /* the first at once */
    for (i = 1; i <= 6000; i++) { /* 600 s in tenths */
        if (ambient_due(&a, 0.1f)) {
            short_gap += i - last < (int)(AMBIENT_MIN * 10.0f) - 1;
            long_gap += i - last > (int)(AMBIENT_MAX * 10.0f) + 1;
            last = i;
            n++;
        }
    }
    CHECK_EQ_INT(short_gap + long_gap, 0);
    CHECK_EQ_INT(n >= 60 && n <= 150, 1);
}

static int crossings(const int16_t *p, int from, int to)
{
    int i, k = 0;

    for (i = from + 1; i < to; i++)
        k += (p[i - 1] < 0) != (p[i] < 0);
    return k;
}

/* How many times the clip starts loud again after near-silence (2 ms
 * windows): its chirps or trills. */
static int onsets(const int16_t *p, int n)
{
    int i, j, top = 1, k = 0, quiet = 1;

    for (i = 0; i < n; i++)
        top = p[i] > top ? p[i] : -p[i] > top ? -p[i] : top;
    for (i = 0; i + 44 <= n; i += 44) {
        int peak = 0;

        for (j = i; j < i + 44; j++)
            peak = p[j] > peak ? p[j] : -p[j] > peak ? -p[j] : peak;
        if (quiet && peak * 10 > top * 3) {
            k++;
            quiet = 0;
        } else if (peak * 10 < top)
            quiet = 1;
    }
    return k;
}

/* The clips sound like what they are; none longer than the thunder. */
static void test_clips(void)
{
    int wind, cricket, n;

    CHECK_EQ_INT(sfx_length(SFX_WIND) <= sfx_length(SFX_THUNDER), 1);
    sfx_render(SFX_WIND, s_clip);
    wind = crossings(s_clip, 0, sfx_length(SFX_WIND)) * 1000 / sfx_length(SFX_WIND);
    sfx_render(SFX_CRICKET, s_clip);
    cricket = crossings(s_clip, 0, sfx_length(SFX_CRICKET)) * 1000 / sfx_length(SFX_CRICKET);
    CHECK_EQ_INT(cricket > 4 * wind, 1); /* the wind a low rush, crickets a high trill */
    CHECK_EQ_INT(onsets(s_clip, sfx_length(SFX_CRICKET)), 6); /* six trills */
    sfx_render(SFX_BIRD, s_clip); /* the chirps rise */
    n = sfx_length(SFX_BIRD);
    CHECK_EQ_INT(crossings(s_clip, 0, n / 3) * 11 / 10 < crossings(s_clip, n * 2 / 3, n), 1);
    CHECK_EQ_INT(onsets(s_clip, n), 3); /* three chirps */
    sfx_render(SFX_DRIP, s_clip); /* a drip falls */
    n = sfx_length(SFX_DRIP);
    CHECK_EQ_INT(crossings(s_clip, 0, n / 4) > crossings(s_clip, n / 2, n * 3 / 4), 1);
}

void test_ambient(void)
{
    test_which();
    test_due();
    test_clips();
}
