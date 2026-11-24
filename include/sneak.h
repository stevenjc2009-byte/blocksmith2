#ifndef SNEAK_H
#define SNEAK_H

#include <stdbool.h>

#include "player.h"
#include "world.h"

/* Sneaking (roadmap row 5-11, kickoff I-24): D-pad Down turns it on and
 * off (controls.c; a toggle, since the thumb on the Circle Pad is the one
 * the D-pad would need). While sneaking the player walks at SNEAK_SCALE of
 * the speed, Minecraft's 1.31 against 4.317 blocks a second, the eye is
 * SNEAK_EYE_DROP lower (Minecraft's 1.62 to 1.27), and standing on the
 * ground it never walks off an edge: as Minecraft does, a move that would
 * leave nothing within SNEAK_STEP under the feet is cut back SNEAK_BACK at
 * a time (along x, then z, then both) until it would not, or is nothing.
 * So the player can lean out until the body's edge is at the drop, no
 * further. In water or in the air only the speed changes. Not saved: each
 * world opens walking. Pure C, no 3DS calls, so the PC tests can run it. */

#define SNEAK_SCALE 0.3f     /* sneaking speed, against walking */
#define SNEAK_EYE_DROP 0.35f /* the eye this much lower */
#define SNEAK_STEP 0.6f      /* a drop deeper than this is an edge */
#define SNEAK_BACK 0.05f     /* a move cut back this much at a time */

/* Feet to eye: PLAYER_EYE, or SNEAK_EYE_DROP lower while sneaking. */
float sneak_eye(bool on);

/* While on, turn the walking speed (*vx, *vz), blocks a second (from
 * walk_velocity()), into the sneaking one for a step of dt seconds:
 * slower, and, standing on the ground out of water, cut back so the step
 * does not carry the player off an edge. Off, it leaves them alone. */
void sneak_walk(bool on, const Player *p, const World *w, float dt, float *vx, float *vz);

#endif
