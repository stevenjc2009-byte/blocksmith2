#ifndef UNDER_H
#define UNDER_H

#include <stdbool.h>
#include <stdint.h>

#include "chunk.h"
#include "dim.h"
#include "sky.h"

/* und- group (row 9-21): the underworld, a second world under the first
 * with its own ground, reached through a rift (under_portal.h). A World's
 * dim says which one it holds (world.h): its chunks come from
 * under_gen_chunk() there, not world_gen_chunk(). Pure C, no 3DS calls, so
 * the PC tests run it. */

enum { UNDER_OVER = DIM_HOME, UNDER_BELOW = DIM_UNDER }; /* World.dim (DIM-1: rows of dim.h's table) */

/* The underworld's ground, by height: rock up to UNDER_FLOOR_TOP (y 0 is
 * never dug, world_break()), caverns between, a lava sea filling every
 * open cell up to UNDER_LAVA_Y, and rock again from UNDER_CEIL_BOTTOM to
 * the top of the world: no sky anywhere. */
#define UNDER_FLOOR_TOP 4
#define UNDER_LAVA_Y 18
#define UNDER_CEIL_BOTTOM 100

/* Chunk (cx, cz) of the underworld of seed into c: every block (cinder
 * rock, air, lava, ash sand on cavern floors, emberglow knots in their
 * roofs), every biome 0. WORLD-4: one chunk in UNDER_VAULT_ONE_IN has a
 * treasure chest in a small lava lake, the chest's state its loot mark
 * (loot.h); no other state. The same for the same seed and chunk. */
#define UNDER_VAULT_ONE_IN 4
void under_gen_chunk(Chunk *c, uint32_t seed, int cx, int cz);

/* What the sky part of a frame draws (skydraw.c). A dimension with the
 * day (dim.h): sky_look() at t, then weather_sky() for the rain's
 * strength, with the sun and moon, clouds and rain. Any other (the
 * underworld's dim red): its row's one look for any t and any weather (no
 * day cycle), and no sky squares, clouds, rain or snow. */
typedef struct {
    SkyLook look;
    bool sky;    /* the sun and moon squares */
    bool clouds;
    bool rain;   /* rain or snow, whatever the weather */
    float fog;   /* the fog starts this share of the way out (sky_fog()'s start over) */
} UnderSky;

void under_sky(int dim, float t, float strength, UnderSky *out);

#endif
