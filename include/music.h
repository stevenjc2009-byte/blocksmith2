#ifndef MUSIC_H
#define MUSIC_H

#include <stdint.h>

#include "sfx.h"

/* Row 6-05: music made in code, as it plays, at SFX_RATE. Calm pieces of
 * MUSIC_BARS_MIN .. MUSIC_BARS_MAX bars: a soft low chord each bar under
 * a slow tune that wanders the five-note scale of the piece's key, with
 * rests. Between pieces, MUSIC_GAP_MIN .. MUSIC_GAP_MAX seconds of
 * silence, and some before the first. Each piece picks its own key, speed
 * and major or minor from the seed, so the music is never the same twice
 * but is the same for the same seed (the tests).
 *
 * Cheap enough to run each frame on the 3DS: a lookup in one tone table
 * and a multiply per note playing per sample, no sin() or exp(). */

#define MUSIC_VOICES 8         /* notes sounding at once, at most */
#define MUSIC_BARS_MIN 16
#define MUSIC_BARS_MAX 28
#define MUSIC_GAP_MIN 60.0f    /* seconds of silence between pieces */
#define MUSIC_GAP_MAX 150.0f
#define MUSIC_FIRST_MIN 8.0f   /* seconds before the first piece */
#define MUSIC_FIRST_MAX 25.0f
#define MUSIC_PEAK 14000       /* loudest sample: under the sound effects */
#define MUSIC_TABLE 1024       /* tone table entries (power of 2) */

typedef struct {
    uint32_t phase, step; /* 32-bit phase through the tone table */
    float amp;            /* now */
    float fall;           /* amp times this each sample */
    float rise;           /* still to come in, for the attack: amp gains this... */
    int rising;           /* ...for this many more samples */
} MusicVoice;

typedef struct {
    uint32_t rng;
    MusicVoice v[MUSIC_VOICES];
    int wait;        /* samples to the next eighth note (or the end of a gap) */
    int eighth;      /* eighth note in the piece; -1 in a gap */
    int eighths;     /* eighth notes in the piece */
    int per_eighth;  /* samples an eighth note, this piece */
    int root;        /* MIDI note of the key */
    int minor;       /* 1: minor five-note scale, 0: major */
    int degree;      /* where the tune is: scale steps above the root's octave up */
    int chord;       /* the piece's chords: which of four progressions */
} Music;

void music_init(Music *m, uint32_t seed);

/* The next n samples of music. Rendering in pieces gives the same samples
 * as rendering all at once. */
void music_render(Music *m, int16_t *out, int n);

/* Is a piece playing (not a gap)? */
int music_playing(const Music *m);

#endif
