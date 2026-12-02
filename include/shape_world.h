#ifndef SHAPE_WORLD_H
#define SHAPE_WORLD_H

#include <stdbool.h>

#include "camera.h"
#include "player.h"
#include "raycast.h"
#include "world.h"

/* shp-: the shaped blocks (shape.h) in the world: their cells' states,
 * putting one down, opening and shutting. */

/* The state of world cell (x, y, z) (chunk_state.h); 0 outside a loaded
 * chunk. */
int world_shape_state(const World *w, int x, int y, int z);

/* The links (shape_links()) of the fence or pane at (x, y, z), from the
 * blocks beside it; 0 for anything else. */
int world_shape_links(const World *w, int x, int y, int z);

/* Set cell (x, y, z) to block with state: the block as world_set() does,
 * then the state, and the chunk marked changed so it is saved. False (and
 * the block may still be set) outside a loaded chunk, or when the chunk
 * has no room for another state (CHUNK_STATE_MAX). The world's watcher
 * hears of a change of state alone too (circ-). */
bool world_set_shape(World *w, int x, int y, int z, int block, int state);

/* Put shaped block b down where the player aims (hit, from cam), as
 * place_block() does, its state from shape_place_state(): turned to face
 * the player, its half from where on the face the aim met it. A slab put
 * on the open half of a slab of its kind, or into a cell holding one,
 * makes the two its base block (a double slab). True, with the cell in
 * *x, *y, *z, when something was put down. */
bool shape_place(World *w, const Player *p, const Camera *cam, const RayHit *hit, int b, int *x, int *y,
                 int *z);

/* Open or shut the trapdoor or gate at (x, y, z) (shape_opens()). False,
 * and nothing changes, for anything else, or when it would swing into the
 * player (who fitted before), or (fxs-) out from under what stands on
 * it: a rail, a plant or a door on its whole top (place_needs_top()), a
 * torch or a lantern on a shut trapdoor or gate. */
bool shape_toggle(World *w, const Player *p, int x, int y, int z);

#endif
