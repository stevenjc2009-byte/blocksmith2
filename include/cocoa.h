#ifndef COCOA_H
#define COCOA_H

#include <stdbool.h>

#include "world.h"

/* cocoa-: cocoa pods grow. A pod is small, then medium, then ripe
 * (block_cocoa_stage(), block_ore.h); the random tick of farm_grow()
 * (farm.h) picks cells, and a young pod picked has a 1 in COCOA_ODDS chance
 * to grow one stage, so about FARM_STAGE_SECONDS * COCOA_ODDS (4.5 minutes)
 * a stage. Only a ripe pod gives DYE_COCOA_BEANS beans, a young one 1
 * (dye_drop_count()). Pure C, no 3DS calls, so the PC tests run it. */

#define COCOA_ODDS 3

/* The pod at (x, y, z) grows one stage, if it is a young pod still on its
 * jungle log: true, its cell in at[0..2] for its chunk to be rebuilt. */
bool cocoa_grow(World *w, int x, int y, int z, int at[3]);

#endif
