#ifndef PLACE_H
#define PLACE_H

#include <stdbool.h>

#include "camera.h"
#include "player.h"
#include "raycast.h"
#include "world.h"

/* Placing blocks (roadmap row 1-09): L puts a block against the face of the
 * block under the crosshair. Pure C, no 3DS calls, so the PC tests can run
 * it. */

/* The spot a hit's face opens onto, where a new block goes: one block from
 * the hit block, out through that face. */
void place_spot(const RayHit *hit, int *x, int *y, int *z);

/* Does block (x, y, z) overlap the player's body? Touching a face is not
 * overlapping, the same rule player_fits() uses, so a block placed beside
 * the player never leaves them stuck. */
bool place_hits_player(const Player *p, int x, int y, int z);

/* Put block b in the spot the hit's face opens onto, written to *x, *y, *z.
 * False, and nothing changes, if b is air, water or not a block, if that
 * spot is above or below the world, in a chunk that is not loaded, or
 * holds anything but air or water (row 4-01: the new block takes the
 * water's place; a torch never goes into water), or if the new block would
 * overlap the player. A torch (row 3-03) instead
 * needs a solid block (block_solid()) under the spot, and may overlap the
 * player: it does not stop them; so does a rail (row 6-06), put down as it
 * comes (rail_lay() then shapes it). */
bool place_block(World *w, const Player *p, const RayHit *hit, int b, int *x, int *y, int *z);

/* Row 9-11, hand_place()'s rule moved here: put b down against the hit's
 * face as L does: a shaped block by shape_place(), any other by
 * place_block() turned to face cam's way, a rail then joined to the rails
 * round it (rail_lay()). True, with the cell in *x, *y, *z, if it went in. */
bool place_hit(World *w, const Player *p, const Camera *cam, const RayHit *hit, int b, int *x, int *y, int *z);

/* fxs-: is the whole top of block (x, y, z) there, for a rail, a plant, a
 * door or a bed to stand on, as in Minecraft? A solid block that is not
 * shaped, or a shaped one whose top face is full (shape_face_full()): a
 * top slab, upside-down stairs, a shut trapdoor in its cell's top; never
 * a bottom slab, upright stairs, an open trapdoor, a fence, a gate or a
 * pane. */
bool place_full_top(const World *w, int x, int y, int z);

/* fxs-: does b need place_full_top() under it: a rail, a plant, a door's
 * lower half? (A bed needs it only to be put down: once down, it keeps
 * its place when its floor goes, as in Minecraft.) */
bool place_needs_top(int b);

#endif
