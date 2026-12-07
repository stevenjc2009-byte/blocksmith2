#ifndef LIGHTNING_H
#define LIGHTNING_H

#include <stdbool.h>
#include <stdint.h>

/* LIGHT-5: lightning in a storm. While the rain is at LIGHTNING_RAIN or
 * more (weather.h's strength) above ground, a flash comes every
 * LIGHTNING_WAIT_MIN to LIGHTNING_WAIT_MAX seconds: for LIGHTNING_FLASH
 * seconds the sky's light and colour are lifted towards white (most at
 * once, fading), and LIGHTNING_THUNDER_MIN to _MAX seconds after it the
 * thunder clip (sfx.h's SFX_THUNDER) is due. Only uniforms change, nothing
 * is rebuilt (skydraw.c). Not saved; each player of a server sees their
 * own. Pure C. */

#define LIGHTNING_RAIN 0.8f
#define LIGHTNING_WAIT_MIN 15.0f
#define LIGHTNING_WAIT_MAX 45.0f
#define LIGHTNING_FLASH 0.25f
#define LIGHTNING_LIFT 0.7f /* the share of the way to white at a flash's start */
#define LIGHTNING_THUNDER_MIN 0.8f
#define LIGHTNING_THUNDER_MAX 2.5f

typedef struct {
    float wait;    /* seconds to the next flash, counted only in a storm */
    float flash;   /* seconds of this flash left */
    float thunder; /* seconds to its thunder, or below 0: none due */
    uint32_t rng;
} Lightning;

void lightning_init(Lightning *l, uint32_t seed);

/* dt seconds of weather of `strength`; outside (above ground, not the
 * underworld): a storm can flash there. True when the thunder is due now
 * (once a flash). Out of a storm, a flash going on still fades and its
 * thunder still comes. */
bool lightning_step(Lightning *l, float strength, bool outside, float dt);

/* How bright the flash is now: 0 none .. 1 its start. */
float lightning_level(const Lightning *l);

/* v (a light or colour channel, 0 .. 1) lifted towards 1 for a flash at
 * `level`. */
float lightning_lift(float v, float level);

/* The same for each colour channel of 0xRRGGBBAA; the alpha is kept. */
uint32_t lightning_lift_rgba(uint32_t rgba, float level);

/* The game's. */
Lightning *lightning_live(void);

#endif
