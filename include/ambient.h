#ifndef AMBIENT_H
#define AMBIENT_H

#include <stdbool.h>
#include <stdint.h>

/* FEAT-9: sounds of the place, now and then. Every AMBIENT_MIN to
 * AMBIENT_MAX seconds (ambient_due()) the game listens once
 * (ambient_pick()) by the sky light at the player's head (light_sky.h):
 *   - shut in (AMBIENT_CAVE or less): a drip, as in a cave;
 *   - half open (a roof, thick leaves): nothing;
 *   - out under the sky (AMBIENT_OPEN or more): the wind in rain
 *     (AMBIENT_RAIN or stronger) and one time in AMBIENT_WIND_ODDS anyway;
 *     else birds by day (dawn to afternoon), crickets at night, the wind at
 *     dusk.
 * In the underworld, none of these. The clips are made in code (sfx.h).
 * Its own random numbers, so the footsteps' and growls' (sfxcue.h) stay as
 * they were. Pure C, no 3DS calls, so the PC tests run it; game_loop.c
 * plays what it picks. */

#define AMBIENT_MIN 4.0f  /* seconds between listens, at least */
#define AMBIENT_MAX 10.0f /* and at most */
#define AMBIENT_CAVE 4    /* sky light at the head this low or lower: shut in */
#define AMBIENT_OPEN 10   /* this high or higher: out under the sky (LIGHT_SKY 15) */
#define AMBIENT_RAIN 0.5f /* weather strength (weather.h): only the wind */
#define AMBIENT_WIND_ODDS 4

typedef struct {
    float wait;   /* seconds to the next listen */
    uint32_t rng; /* 0: not yet started (a zeroed Ambient works) */
} Ambient;

/* dt seconds on: true once each time a listen is due. */
bool ambient_due(Ambient *a, float dt);

/* What to play now: an SFX_* id and *volume (0 .. 1), or -1 for nothing.
 * sky: the sky light at the head (0 .. LIGHT_SKY); daytime as sky.h's;
 * rain: the weather's strength; over: in the overworld (not the underworld). */
int ambient_pick(Ambient *a, int sky, float daytime, float rain, bool over, float *volume);

#endif
