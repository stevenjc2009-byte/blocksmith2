#ifndef SAPLING_H
#define SAPLING_H

#include <stdbool.h>
#include <stdint.h>

#include "world.h"

/* Saplings (blk- group, blk.h): they drop from leaves, go down on grass,
 * snowy grass, dirt or farmland, and grow into their tree. Pure C, no 3DS
 * calls, so the PC tests run it.
 *
 * Growing: the farm clock's random picks (farm.h) find a sapling as they
 * find wheat; one picked has a 1 in SAPLING_ODDS chance to grow, so a
 * sapling takes about FARM_STAGE_SECONDS * SAPLING_ODDS (6 minutes) on
 * average, sooner or later at random. It becomes the tree the world's
 * generator grows (tree_shape(), trees.h): oak, birch, spruce, jungle or
 * acacia from one sapling; a dark oak only from a 2 x 2 of dark oak
 * saplings (one alone never grows); a 2 x 2 of jungle saplings makes a
 * giant jungle tree. Its logs need air, a plant or leaves in every cell
 * (and the whole tree loaded chunks, inside the world), or it waits and
 * tries again on a later pick; its leaves only fill air and plants. */

#define SAPLING_ODDS 4
#define SAPLING_DROP_CHANCE 20 /* leaves drop their sapling 1 time in this many */

/* May a sapling go on top of ground? */
bool sapling_ground_ok(int ground);

/* Does the leaves block broken at (x, y, z) in the world of seed drop its
 * sapling? 1 in SAPLING_DROP_CHANCE, a hash of the place, apart from the
 * apple's (item.h). */
bool sapling_drops(uint32_t seed, int x, int y, int z, int block);

/* Grow the sapling at (x, y, z) into its tree, salt deciding the tree's
 * height and leaf gaps. True if it grew (the world changed); false leaves
 * the world as it was (no sapling there, or no room). */
bool sapling_grow(World *w, int x, int y, int z, uint32_t salt);

/* After farm_grow() changed (x, y, z): if a tree grew there (a log stands
 * there now), the box of chunks (cx0, cz0, cx1, cz1, inclusive) holding
 * every cell within reach columns of any cell the tree can have changed
 * (TREES_REACH of its trunk, which may be the 2 x 2's other columns), and
 * the one-cell ring a mesh samples, and true; false for wheat. */
bool sapling_tree_box(const World *w, int x, int y, int z, int reach, int box[4]);

#endif
