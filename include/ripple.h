#ifndef RIPPLE_H
#define RIPPLE_H

#include <stdint.h>

#include "particles.h"
#include "world.h"

/* LIGHT-14: rain splashing on the ground. While it rains (weather.h's
 * strength at RIPPLE_RAIN or more) about RIPPLE_RATE times a second at full
 * rain (fewer as it eases), a column within WEATHER_RADIUS of the eye that
 * is neither dry nor snowy (weather_dry(), weather_snows()) gets a ripple
 * on its top: RIPPLE_BITS tiny bits of water's tile hop RIPPLE_HOP blocks a
 * second up and RIPPLE_OUT out, in a ring, and are gone in RIPPLE_LIFE
 * seconds. They go in the break bits' pool (particles.h), so the drawing
 * is the bits' own; the grey sky and dimmer light of rain were already
 * there (weather_sky()). Lit as open sky (a top always sees it): no light
 * lookup per ripple. Pure C, not saved, each player's own. */

#define RIPPLE_RAIN 0.5f
#define RIPPLE_RATE 12.0f
#define RIPPLE_BITS 3
#define RIPPLE_HOP 1.2f
#define RIPPLE_OUT 0.6f
#define RIPPLE_LIFE 0.25f

typedef struct {
    float clock; /* seconds to the next ripple */
    uint32_t rng;
} Ripples;

void ripples_init(Ripples *r, uint32_t seed);

/* dt seconds of rain of `strength` round the eye at (x, z) in w (0 where it
 * cannot rain: the underworld). Returns the ripples made. */
int ripples_step(Ripples *r, Particles *ps, const World *w, float strength, float x, float z, float dt);

#endif
