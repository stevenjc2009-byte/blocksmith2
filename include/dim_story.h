#ifndef DIM_STORY_H
#define DIM_STORY_H

#include <stdbool.h>

#include "dim.h"
#include "dim_banner.h"

/* DIM-12: the dimensions' story loop. Every row after home has a key (the
 * block in a rift frame's keystone corner, DIM-2) that is found in the
 * dimension before it in the chain (its row's key_from): a key from each
 * dimension opens the next. Each dimension tells the player, as they
 * arrive, what to look for there (the clue of the first row whose key lies
 * there and that they have not reached), and breaking a key block where it
 * belongs shows its clue again. A row is reached once its rift pair is
 * linked (under.dat), so the story needs no file of its own. Pure C, no
 * 3DS calls, so the PC tests run it. */

/* The first row whose key is found in here and not reached; -1 if none. */
int dim_story_next(int here, const bool reached[DIM_COUNT]);

/* The row whose key block is block, found in here; -1 if none. */
int dim_story_key(int here, int block);

/* Which rows the player has reached: home always, the rest by their
 * linked rift pair or by being there now (under_link()). */
void dim_story_reached(bool reached[DIM_COUNT]);

/* The player arrived in here (dim_banner_see() started its name): the
 * clue of what to look for there follows the name, if any is left. */
void dim_story_arrive(DimBanner *b, int here, const bool reached[DIM_COUNT]);

/* block was broken in here: a key not yet used shows its clue. */
void dim_story_broke(DimBanner *b, int here, int block, const bool reached[DIM_COUNT]);

#endif
