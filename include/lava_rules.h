#ifndef LAVA_RULES_H
#define LAVA_RULES_H

#include <stdbool.h>
#include <stdint.h>

#include "water_rules.h"
#include "world.h"

/* fxi-: lava flows, as Minecraft's does in the overworld: slower than water
 * (a turn every LAVA_FLOW_STEPS of water's steps: 1.5 s to water's 0.25)
 * and only 3 blocks out from a source (levels 1 to LAVA_LEVEL_MAX, each
 * block out one more), looking only LAVA_FLOW_SLOPE blocks on for a drop.
 * It never makes a new source. Its cells wait in water's queue and take
 * their turns there (water_flow.h), by these rules. Meeting water: still
 * lava water touches turns to obsidian, flowing or falling lava to
 * cobblestone, and lava running down into water turns that to stone.
 * Pure C, so the PC tests can run it. */

#define LAVA_FLOW_STEPS 6 /* water's steps to one of lava's */
#define LAVA_FLOW_SLOPE 2
#define LAVA_LEVEL_MAX 3
#define LAVA_FALLING 4

/* The level of block b (block.h): 0 for still lava (BLOCK_LAVA), 1 to
 * LAVA_LEVEL_MAX flowing, LAVA_FALLING falling; -1 if b is not lava. */
int lava_level(int b);

/* The lava at level 0 to LAVA_FALLING; BLOCK_AIR for any other number. */
int lava_block(int level);

/* What a turn of lava cell (x, y, z) makes it, before it spreads: obsidian
 * (still) or cobblestone (flowing, falling) if water touches it from a
 * side or above; else for flowing and falling lava falling if lava is
 * above it, else one level more than the most lava beside it, or air. */
int lava_rules_new(const World *w, int x, int y, int z);

/* Where lava b at (x, y, z) spreads, as water_rules_spread() (down first:
 * falling lava, or stone where it runs down into water; else the sides
 * on the way to the nearest drop); returns how many (0 to
 * WATER_SPREAD_MAX). */
int lava_rules_spread(const World *w, int x, int y, int z, int b,
                      WaterWrite out[WATER_SPREAD_MAX]);

/* Does row[0 .. n - 1] hold any flowing or falling lava? n a multiple of
 * 4; four bytes at a time, as water_row_flowing(). */
bool lava_row_flowing(const uint8_t *row, int n);

#endif
