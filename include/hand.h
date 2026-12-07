#ifndef HAND_H
#define HAND_H

#include <stdbool.h>

#include "break.h"
#include "camera.h"
#include "mat4.h"
#include "player.h"
#include "raycast.h"
#include "world.h"

/* What the player's hand does (roadmap row 3-05): R breaks the block under
 * the crosshair and throws its bits (particles.h), L puts the chosen block
 * against the face looked at, both swing the held block (held.h), and the
 * held block and the bits are drawn. 3DS only (it draws); the rules it uses
 * are in place.c, particles.c and held.c, which the PC tests run.
 *
 * The held block and the bits are lit by the torches round them: the bits
 * by the light of the cell they broke from (a torch's bits glow), the held
 * block by the light of the cell the eye is in, worked out again when the
 * eye moves to another cell, a torch is placed or broken, the hand changes
 * a block, or HAND_LIGHT_REFRESH seconds have gone (chunks loaded). */

#define HAND_LIGHT_REFRESH 0.5f /* seconds */


/* The block under the crosshair, if one is in reach (row 5-05: what R
 * is digging). */
bool hand_looked_at(const World *w, const Camera *cam, RayHit *hit);

/* Overnight 11-30: water. Something went into the water at (x, y, z) (y
 * the surface): a splash of drops (particles_splash()). */
void hand_splash(const World *w, float x, float y, float z);

/* LIGHT-14: dt seconds of rain of `strength` (0 where it cannot rain) round
 * the eye at (x, z): ripples in the bits' pool (ripple.h). */
void hand_rain(const World *w, float strength, float x, float z, float dt);

/* sq-: a squid at (x, y, z) was hit: a puff of ink (particles_ink()). */
void hand_ink(const World *w, float x, float y, float z);
/* pets-: a taming try at (x, y, z): hearts if ok, else smoke (particles_pet()). */
void hand_pet_burst(const World *w, float x, float y, float z, bool ok);
/* MP-1: another player at (x, y, z) was hurt: a red puff. */
void hand_hit_mark(const World *w, float x, float y, float z);

/* R held on a block being dug (row 5-05): swing again whenever the last
 * swing is over. */
void hand_dig(void);

/* R: swing, break the block under the crosshair (if one is in reach), throw
 * its bits (and a torch's that stood on it) and rebuild the chunks it
 * changes; what broke, and where, in *broke. False only if a rebuild ran
 * out of memory. */
bool hand_break(World *w, const Camera *cam, HandBroke *broke);

/* Row 9-11: block `broke` (break_cell()) is out of the world: its bits, and
 * the rebuild of the chunks round it. False only if a rebuild ran out of
 * memory. */
bool hand_broke_after(World *w, const HandBroke *broke);

/* Row 9-11: a block went in at (x, y, z): the rebuild round it, and the
 * held block's light worked out again. False only if a rebuild ran out of
 * memory. */
bool hand_placed_after(World *w, int x, int y, int z);

/* L: swing, put block b against the face under the crosshair (not inside
 * the player) and rebuild the chunks round the new block; *placed says
 * whether it went in (row 5-05: survival uses one up), and at where (row
 * 7-10: a sign asks for its words there). False only if a rebuild ran out
 * of memory. */
bool hand_place(World *w, const Camera *cam, const Player *player, int b, bool *placed, int at[3]);

/* Row 5-10: L on the door at (x, y, z): swing, open or shut it
 * (door_toggle()) and rebuild the chunks round it. False only if a
 * rebuild ran out of memory. */
bool hand_door(World *w, const Player *player, int x, int y, int z);

/* Row 6-03b: L tilled or planted at (x, y, z) (use_farm()): swing and
 * rebuild the chunks round it. False only if a rebuild ran out of memory. */
bool hand_farm(const World *w, int x, int y, int z);

/* Move the swing and the bits on by dt seconds. */
void hand_step(const World *w, float dt);

/* LIGHT-17: dt seconds of the specks round the eye at (x, y, z)
 * (specks.h): in a cave or the underworld (`underworld`). */
void hand_air(const World *w, bool underworld, float x, float y, float z, float dt);

/* Draw the bits, in the world (mvp, with the world's fog). After
 * meshes_draw() and before meshes_draw_water() (row 4-01), so bits behind
 * the water show through it. */
void hand_draw_bits(const Camera *cam, const Mat4 *mvp);

/* Draw block `held` (BLOCK_*; air: nothing) in the bottom right, over
 * everything (proj, no fog). Last of the world's draws, after the water;
 * leaves the fog off. */
void hand_draw_held(const World *w, const Camera *cam, const Mat4 *proj, int held);

/* Row 7-08, for the figure in the third person views (figure.h): the
 * torch light at the eye, as the held block gets it, and how far into a
 * swing the hand is (held_dip(): 0 still, up to 1). */
float hand_light(const World *w, const Camera *cam);
float hand_swing(void);

/* The walk's phase (radians) and amp (0 .. 1), FigureWalk's: the held thing sways with it. */
void hand_bob(float phase, float amp);

/* Free the bits' and the held block's vertex memory. */
void hand_exit(void);

#endif
