#include <stdlib.h>
#include <string.h>

#include "music.h"
#include "test.h"

/* Row 6-05: the music made in code. Silence before the first piece; then
 * pieces of the right length with gaps of silence between; never louder
 * than MUSIC_PEAK, but heard; the same for a seed however it is rendered,
 * and not the same for another seed. */

#define SEC SFX_RATE
#define WHOLE (30 * SEC)

static int16_t s_a[WHOLE], s_b[WHOLE];

static void music_same(void)
{
    Music m;
    int at, k;

    music_init(&m, 7);
    music_render(&m, s_a, WHOLE);
    music_init(&m, 7);
    for (at = 0; at < WHOLE; at += k) { /* in odd pieces */
        k = 1 + (at * 7 + 333) % 1777;
        if (k > WHOLE - at)
            k = WHOLE - at;
        music_render(&m, s_b + at, k);
    }
    CHECK_EQ_INT(memcmp(s_a, s_b, sizeof s_a) == 0, 1);
    music_init(&m, 8); /* another seed: other music */
    music_render(&m, s_b, WHOLE);
    CHECK_EQ_INT(memcmp(s_a, s_b, sizeof s_a) != 0, 1);
}

/* Twenty minutes of seed's music, a second at a time: pieces and gaps. */
static void music_shape(uint32_t seed)
{
    Music m;
    int s, i, peak = 0, pieces = 0, bad_piece = 0, bad_gap = 0, loud_gap = 0, quiet_piece = 0;
    int first = -1, began = 0, ended = -1;

    music_init(&m, seed);
    for (s = 0; s < 20 * 60; s++) {
        int was = music_playing(&m), pk = 0;

        music_render(&m, s_a, SEC);
        for (i = 0; i < SEC; i++)
            if (abs(s_a[i]) > pk)
                pk = abs(s_a[i]);
        if (pk > peak)
            peak = pk;
        if (!was && music_playing(&m)) { /* a piece began this second */
            if (first < 0)
                first = s;
            else
                bad_gap += !(s - ended >= MUSIC_GAP_MIN - 1 && s - ended <= MUSIC_GAP_MAX + 1);
            began = s;
            pieces++;
        }
        if (was && !music_playing(&m)) { /* and ended */
            ended = s;
            bad_piece += !(s - began >= 45 && s - began <= 125);
        }
        if (music_playing(&m) && was && s - began > 2) { /* well into a piece: heard */
            long sum = 0;

            for (i = 0; i < SEC; i++)
                sum += abs(s_a[i]);
            quiet_piece += sum / SEC < 120;
        }
        if (!music_playing(&m) && ended >= 0 && s - ended > 25) /* well into a gap: silent */
            loud_gap += pk != 0;
    }
    CHECK_EQ_INT(first >= (int)MUSIC_FIRST_MIN - 1 && first <= (int)MUSIC_FIRST_MAX + 1, 1);
    CHECK_EQ_INT(pieces >= 5 && pieces <= 14, 1);
    CHECK_EQ_INT(bad_piece, 0);
    CHECK_EQ_INT(bad_gap, 0);
    CHECK_EQ_INT(loud_gap, 0);
    CHECK_EQ_INT(quiet_piece, 0);
    CHECK_EQ_INT(peak > MUSIC_PEAK / 2 && peak <= MUSIC_PEAK, 1);
}

/* The progression suits the key: major pieces use progression 0 or 3,
 * minor ones 1 or 2, and a piece never repeats the one before it. */
static void music_progression(uint32_t seed)
{
    Music m;
    int s, was = 0, prev = -1, pieces = 0, bad_fit = 0, repeats = 0, minors = 0, majors = 0;

    music_init(&m, seed);
    for (s = 0; s < 120 * 60; s++) {
        music_render(&m, s_a, SEC);
        if (!was && music_playing(&m)) {
            int ok = m.minor ? (m.chord == 1 || m.chord == 2) : (m.chord == 0 || m.chord == 3);

            bad_fit += !ok;
            repeats += m.chord == prev;
            prev = m.chord;
            minors += m.minor;
            majors += !m.minor;
            pieces++;
        }
        was = music_playing(&m);
    }
    CHECK_EQ_INT(pieces >= 25, 1);
    CHECK_EQ_INT(bad_fit, 0);
    CHECK_EQ_INT(repeats, 0);
    CHECK_EQ_INT(minors > 3 && majors > 3, 1);
}

void test_music(void)
{
    music_progression(1);
    music_progression(99);
    music_same();
    music_shape(1);
    music_shape(2026);
    music_shape(0xBEEF);
}
