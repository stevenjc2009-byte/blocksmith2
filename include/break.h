#ifndef BREAK_H
#define BREAK_H

#include <stdbool.h>

#include "world.h"

/* What breaking a block does to the world (rows 3-05, 5-10, itm-, fxs-),
 * apart from the bits, the rebuild and the drops: moved out of hand.c so
 * the PC tests and the map's touch build (maptouch.h, row 9-11) run it.
 * Pure C, no 3DS calls. */

/* What a break broke (rows 5-04 and 5-05: what it drops, use.h). */
typedef struct {
    int block; /* BLOCK_AIR if nothing broke */
    int x, y, z;
    int above; /* a torch or plant that stood on it and went too; BLOCK_AIR if none */
    int above_n; /* itm-: how many of above went (sugar cane: its stalk); 0 if none */
    int hung;  /* the ladders on its sides that fell with it (world_hung()); 0 if none */
    int state; /* fxs-: its cell's state (chunk_state.h) before it broke: SHAPE_DOUBLE (use_broke_cell()) */
} HandBroke;

/* Break the block at (x, y, z) as R does (world_break(), and what goes
 * with it), filling *br. False, and br->block BLOCK_AIR, if world_break()
 * refused it. */
bool break_cell(World *w, int x, int y, int z, HandBroke *br);

#endif
