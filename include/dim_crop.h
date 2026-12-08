#ifndef DIM_CROP_H
#define DIM_CROP_H

#include <stdint.h>

#include "world.h"

/* DIM-17: dimension-shifted crops. A dimension's row can name a seed found
 * there (crop_seed, dropped now and then by its crop_from block instead of
 * the block itself) and what it grows into (crop_yield). Carried home and
 * planted on farmland, the seed grows as wheat does (the same stages and
 * look), its cells marked with the row's number (chunk_state.h, saved with
 * the chunk), and the ripe plant gives the row's yield and more of its
 * seeds, so it is farmed in the overworld from then on. The underworld's:
 * ember seeds from its ash, ember wheat (food). Pure C,
 * no 3DS calls, so the PC tests run it. */

#define DIM_CROP_SEED_ONE_IN 6 /* a crop_from block broken: its seed instead, one time in this many */
#define DIM_CROP_FOOD 4        /* ember wheat eaten: food points (bread's is 5) */

/* The row whose shifted wheat cell (block, state) is; 0 for any other cell. */
int dim_crop_of(int block, int state);

/* The row whose seed held is; 0 if none. */
int dim_crop_planted(int held);

/* What breaking block at (x, y, z) drops instead of itself: a row's seed
 * (one time in DIM_CROP_SEED_ONE_IN, by the place), or 0. */
int dim_crop_seed_drop(uint32_t seed, int x, int y, int z, int block);

/* Set (x, y, z) to block, a shifted crop keeping its mark (it grows a
 * stage, or bone meal ripens it). */
void dim_crop_set(World *w, int x, int y, int z, int block);

/* The seed and the yield's icons (dim_tiles.h), and the yield's food; -1
 * and 0 for any other item. */
int dim_crop_tile(int id);
int dim_crop_food(int id);

#endif
