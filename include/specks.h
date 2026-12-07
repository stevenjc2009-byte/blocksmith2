#ifndef SPECKS_H
#define SPECKS_H

#include <stdbool.h>
#include <stdint.h>

#include "particles.h"

/* LIGHT-17: floating specks in caves and the underworld. Where the sky's
 * light at the eye is under SPECKS_DARK (a cave), or anywhere in the
 * underworld, up to SPECKS_MAX tiny bits float round the eye, a new one
 * every SPECKS_EVERY seconds: each starts up to SPECKS_REACH blocks away
 * on each axis, drifts SPECKS_DRIFT blocks a second at most (the
 * underworld's embers rise SPECKS_RISE as well) and lives SPECKS_LIFE_MIN
 * to SPECKS_LIFE_MAX seconds; one left more than 2 * SPECKS_REACH away
 * ends at once. Out of the dark no new ones come and the rest run out.
 * They show a piece of TILE_SPECK (pale dust; embers in the underworld)
 * with at least SPECKS_GLOW torch light, so they are seen in the dark.
 * hand.c draws them with the break bits (particles_pack()); the cost is
 * only their SPECKS_MAX squares. Pure C, not saved, each player's own. */

#define SPECKS_MAX 30
#define SPECKS_DARK 0.25f
#define SPECKS_EVERY 0.1f
#define SPECKS_REACH 5.0f
#define SPECKS_DRIFT 0.25f
#define SPECKS_RISE 0.35f
#define SPECKS_LIFE_MIN 3.0f
#define SPECKS_LIFE_MAX 6.0f
#define SPECKS_GLOW 0.5f

typedef struct {
    Particles ps;  /* only the first SPECKS_MAX are used */
    float clock;   /* seconds to the next new one */
} Specks;

void specks_init(Specks *s);

/* Do specks float where the eye is: in the underworld, or where the sky's
 * light at the eye (0 .. 1, light_t_sky()) is under SPECKS_DARK. */
bool specks_here(bool underworld, float eye_sky);

/* dt seconds on, the eye at (x, y, z) with light t there (light.h's t);
 * `here` from specks_here(), `underworld` for the embers. */
void specks_step(Specks *s, bool here, bool underworld, float x, float y, float z, float t, float dt);

/* How many there are now. */
int specks_live(const Specks *s);

#endif
