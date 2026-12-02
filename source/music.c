#include "music.h"

#include <math.h>
#include <stdbool.h>

#define GAIN 5000.0f       /* a note at amp 1 peaks about here */
#define ATTACK 176         /* samples a note takes to come in: 8 ms, no click */
#define SILENT 0.0004f     /* a note this quiet is over */

_Static_assert(MUSIC_TABLE == 1024, "music_render() indexes the table by phase >> 22");

static const int k_scale[2][5] = { { 0, 2, 4, 7, 9 },     /* major five-note */
                                   { 0, 3, 5, 7, 10 } };  /* minor five-note */

/* Chords a bar, as scale steps above the root, four bars round. */
static const int k_prog[4][4] = { { 0, 3, 4, 0 }, { 0, 4, 3, 2 }, { 0, 2, 3, 4 }, { 0, 3, 0, 4 } };

/* Which of the four progressions suit each key: major, minor. */
static const int k_fit[2][2] = { { 0, 3 }, { 1, 2 } };

static float s_table[MUSIC_TABLE]; /* one cycle of the tone, peak 1 */
static bool s_table_made;

static void make_table(void)
{
    float peak = 0.0f;
    int i;

    for (i = 0; i < MUSIC_TABLE; i++) { /* soft, a little like a struck string */
        float x = 6.2831853f * (float)i / MUSIC_TABLE;

        s_table[i] = sinf(x) + 0.35f * sinf(2.0f * x) + 0.12f * sinf(3.0f * x);
        if (fabsf(s_table[i]) > peak)
            peak = fabsf(s_table[i]);
    }
    for (i = 0; i < MUSIC_TABLE; i++)
        s_table[i] /= peak;
    s_table_made = true;
}

static uint32_t next(Music *m)
{
    m->rng ^= m->rng << 13;
    m->rng ^= m->rng >> 17;
    m->rng ^= m->rng << 5;
    return m->rng;
}

/* lo .. hi, evenly. */
static float between(Music *m, float lo, float hi)
{
    return lo + (hi - lo) * (float)(next(m) % 10001u) / 10000.0f;
}

/* Start MIDI note `note` at loudness amp (0 .. 1), dying away over about
 * tau seconds, in the quietest voice. */
static void play(Music *m, int note, float amp, float tau)
{
    MusicVoice *v = &m->v[0];
    float hz = 440.0f * powf(2.0f, (float)(note - 69) / 12.0f);
    int i;

    for (i = 1; i < MUSIC_VOICES; i++)
        if (m->v[i].amp + (float)m->v[i].rising < v->amp + (float)v->rising)
            v = &m->v[i];
    v->phase = 0;
    v->step = (uint32_t)(hz / SFX_RATE * 4294967296.0);
    v->amp = 0.0f;
    v->rising = ATTACK;
    v->rise = amp / ATTACK;
    v->fall = expf(-1.0f / (SFX_RATE * tau));
}

/* The MIDI note scale step `deg` above the root, an octave up. */
static int tune_note(const Music *m, int deg)
{
    return m->root + 12 + 12 * (deg / 5) + k_scale[m->minor][deg % 5];
}

static void start_piece(Music *m)
{
    float bpm = between(m, 58.0f, 76.0f);
    int was_chord = m->chord;
    int bars = MUSIC_BARS_MIN + (int)(next(m) % (MUSIC_BARS_MAX - MUSIC_BARS_MIN + 1));

    bars = (bars + 3) / 4 * 4; /* whole four-bar phrases */
    if (bars > MUSIC_BARS_MAX)
        bars -= 4;
    m->per_eighth = (int)(SFX_RATE * 60.0f / bpm / 2.0f);
    m->eighths = bars * 8;
    m->root = 48 + (int)(next(m) % 8u);
    m->minor = (int)(next(m) % 2u);
    m->degree = 5 + (int)(next(m) % 5u);
    /* The progression suits the key, and is never the last piece's. */
    m->chord = k_fit[m->minor][next(m) % 2u];
    if (m->chord == was_chord)
        m->chord = k_fit[m->minor][0] == m->chord ? k_fit[m->minor][1] : k_fit[m->minor][0];
    m->eighth = 0;
}

/* What plays on this eighth note. */
static void eighth(Music *m)
{
    int e = m->eighth, in_bar = e % 8, bar = e / 8, in_phrase = e % 32;
    int last = e >= m->eighths - 8; /* the last bar: home */
    const int *prog = k_prog[m->chord & 3];

    if (in_bar == 0) { /* the chord, low and long */
        int c = last ? 0 : prog[bar % 4];
        int low = m->root - 12 + k_scale[m->minor][c];

        play(m, low, 0.50f, 3.0f);
        play(m, m->root + k_scale[m->minor][(c + 2) % 5] + ((c + 2) >= 5 ? 12 : 0), 0.22f, 2.5f);
    }
    if (last) { /* the tune lands on the root, then rests */
        if (in_bar == 0)
            play(m, tune_note(m, 5), 0.5f, 2.2f);
        return;
    }
    if (in_phrase >= 24) { /* a phrase's last bar: one long note on the chord, then rest */
        if (in_phrase == 24) {
            int c = prog[bar % 4], d = m->degree;

            while (d % 5 != c && d % 5 != (c + 2) % 5) /* down to a note of the chord */
                d--;
            if (d < 3)
                d += 5;
            m->degree = d;
            play(m, tune_note(m, d), between(m, 0.40f, 0.55f), 2.0f);
        }
        return;
    }
    if (next(m) % 100u < (in_bar % 2 == 0 ? 55u : 18u)) {
        static const int k_step[8] = { -2, -1, -1, 0, 1, 1, 2, -1 };

        m->degree += k_step[next(m) % 8u];
        if (m->degree < 3)
            m->degree = 4;
        if (m->degree > 12)
            m->degree = 11;
        play(m, tune_note(m, m->degree), between(m, 0.32f, 0.58f), 1.4f);
    }
}

/* The next eighth note, or the start or end of a piece. */
static void beat(Music *m)
{
    if (m->eighth < 0)
        start_piece(m);
    if (m->eighth >= m->eighths) { /* the piece is over: a gap */
        m->eighth = -1;
        m->wait = (int)(between(m, MUSIC_GAP_MIN, MUSIC_GAP_MAX) * SFX_RATE);
        return;
    }
    eighth(m);
    m->eighth++;
    m->wait = m->per_eighth;
}

void music_init(Music *m, uint32_t seed)
{
    int i;

    if (!s_table_made)
        make_table();
    m->rng = seed ? seed : 0x2545F491u;
    for (i = 0; i < MUSIC_VOICES; i++) {
        m->v[i].phase = m->v[i].step = 0;
        m->v[i].amp = 0.0f;
        m->v[i].fall = 1.0f;
        m->v[i].rise = 0.0f;
        m->v[i].rising = 0;
    }
    m->eighth = -1;
    m->eighths = 0;
    m->per_eighth = 1;
    m->root = 48;
    m->minor = 0;
    m->degree = 5;
    m->chord = -1; /* none yet */
    m->wait = (int)(between(m, MUSIC_FIRST_MIN, MUSIC_FIRST_MAX) * SFX_RATE);
}

void music_render(Music *m, int16_t *out, int n)
{
    while (n > 0) {
        int k, i, j;

        if (m->wait <= 0)
            beat(m);
        k = n < m->wait ? n : m->wait;
        for (j = 0; j < k; j++)
            out[j] = 0;
        for (i = 0; i < MUSIC_VOICES; i++) { /* each note in turn over the k samples */
            MusicVoice *v = &m->v[i];
            float amp = v->amp;
            uint32_t phase = v->phase;

            if (amp == 0.0f && v->rising == 0)
                continue;
            for (j = 0; j < k; j++) {
                int s = out[j] + (int)(s_table[phase >> 22] * amp * GAIN);

                out[j] = (int16_t)(s > MUSIC_PEAK ? MUSIC_PEAK : s < -MUSIC_PEAK ? -MUSIC_PEAK : s);
                phase += v->step;
                if (v->rising > 0) {
                    amp += v->rise;
                    v->rising--;
                } else {
                    amp *= v->fall;
                }
            }
            v->amp = v->rising == 0 && amp < SILENT ? 0.0f : amp;
            v->phase = phase;
        }
        out += k;
        n -= k;
        m->wait -= k;
    }
}

int music_playing(const Music *m)
{
    return m->eighth >= 0;
}
