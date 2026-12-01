#ifndef CANE_H
#define CANE_H

#include <stdbool.h>

#include "world.h"

/* itm- group: sugar cane (BLOCK_SUGAR_CANE, a plant), as Minecraft's. Pure
 * C, no 3DS calls, so the PC tests run it.
 *
 * It stands on grass, dirt or sand with water (block_is_water()) beside
 * that ground on one of its four sides, or on more sugar cane. Breaking a
 * piece breaks every piece above it (world_break()), and each piece drops
 * itself. The world's generator puts stalks 1 to CANE_MAX high on the
 * ground beside water (trees_cane.c).
 *
 * Growing: the farm clock's random picks (farm.h) find a piece as they find
 * wheat; one picked has a 1 in CANE_ODDS chance to grow its stalk a piece,
 * up to CANE_MAX pieces: about FARM_STAGE_SECONDS * CANE_ODDS (18 minutes)
 * a piece, as Minecraft's random ticks give. */

#define CANE_MAX 3
#define CANE_ODDS 12

/* May sugar cane go at (x, y, z): on cane, or on grass, dirt or sand with
 * water beside that ground? */
bool cane_soil_ok(const World *w, int x, int y, int z);

/* How many pieces of sugar cane stand from (x, y, z) up, (x, y, z) itself
 * the first (0 if it is not sugar cane). */
int cane_stalk(const World *w, int x, int y, int z);

/* Grow the stalk (x, y, z) is a piece of by one piece on its top, if it is
 * under CANE_MAX pieces and air is over it. True if it grew, the new
 * piece's place in at[0..2]; false leaves the world as it was. */
bool cane_grow(World *w, int x, int y, int z, int at[3]);

#endif
