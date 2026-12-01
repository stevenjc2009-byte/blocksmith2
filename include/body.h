#ifndef BODY_H
#define BODY_H

#include <stdbool.h>

#include "shape.h"
#include "world.h"

/* fxs-: a box (a body: the player's, an animal's, a boat's or cart's)
 * against the world's blocks. What stops it is what stops the player
 * (player_solid()): the whole cell of a solid block, a shut door or a bed,
 * but only the boxes of a shaped block (shape_boxes(): a slab's half, a
 * stair's steps, a fence's post standing SHAPE_FENCE_HIGH tall), so a body
 * walks up onto a slab and stands on it at its top. Pure C, so the PC tests
 * run it. */

/* The boxes of cell (i, j, k) a body meets, in world units: a shaped
 * block's (a fence's reaching into the cell above), the whole cell for
 * anything else player_solid(), else none. Returns how many. */
int body_cell_boxes(const World *w, int i, int j, int k, ShapeBox out[SHAPE_BOXES_MAX]);

/* Does the box from lo to hi overlap one of them (touching is not
 * overlapping)? If so and edge is not NULL, *edge is how far along axis a
 * (0 x, 1 y, 2 z) a move that way (dir +1 or -1) can go: the nearest face
 * of what it overlaps, seen from where it came (dir -1 on y: the highest
 * top it overlaps, where it lands). */
bool body_box_hits(const World *w, const float lo[3], const float hi[3], int axis, int dir, float *edge);

/* Is point (x, y, z) inside a block that stops a dropped item
 * (block_solid(): its whole cell, or a shaped block's boxes)? If so and
 * top is not NULL, *top is the top of the box it is in (where a drop
 * falling onto it rests). */
bool body_point_solid(const World *w, float x, float y, float z, float *top);

#endif
