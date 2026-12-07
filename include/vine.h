#ifndef VINE_H
#define VINE_H

#include <stdbool.h>

#include "world.h"

/* BLK-20: vines (block.h's BLOCK_VINE, block_more_ids.h). One id, with no
 * state: a vine hangs on the side of any solid block beside its cell, and
 * is drawn as a panel on each such side (mesh_vine()). It is not solid, is
 * climbed like a ladder (player_on_ladder()), and goes when it has no
 * block beside it: breaking one beside it (world_break()) lets the vines
 * round it settle (vine_settle()). Pure C, so the PC tests run it. */

/* Which of the cell's four sides have a solid block against them, as bits
 * 1 << FACE_* of FACE_POS_X, FACE_NEG_X, FACE_POS_Z, FACE_NEG_Z (0 if none). */
int vine_walls(const World *w, int x, int y, int z);

/* May a vine be in the cell: a block stands against one of its sides? */
bool vine_walled(const World *w, int x, int y, int z);

/* The cell (x, y, z) has changed: every vine on a side of it with no
 * block left beside it is cleared (to air, dropping nothing). */
void vine_settle(World *w, int x, int y, int z);

#endif
