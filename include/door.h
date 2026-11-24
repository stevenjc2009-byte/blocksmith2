#ifndef DOOR_H
#define DOOR_H

#include <stdbool.h>

#include "player.h"
#include "world.h"

/* Row 5-10: opening and shutting a door (block.h: BLOCK_DOOR, two cells
 * high, each half its own id). */

/* L on the door half at (x, y, z): it and its other half swing open, or
 * shut, both facing the way they did. A door does not shut on the player:
 * false, and nothing changes, if either of its cells holds part of p
 * (place_hits_player()), as for anything that is not a door. True once it
 * has turned. */
bool door_toggle(World *w, const Player *p, int x, int y, int z);

#endif
