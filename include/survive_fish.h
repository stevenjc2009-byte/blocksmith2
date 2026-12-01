#ifndef SURVIVE_FISH_H
#define SURVIVE_FISH_H

#include <stdbool.h>

#include "dropped.h"
#include "mat4.h"
#include "survive.h"

/* sto-: fishing in the game (fish.h): the 3DS glue, split from survive.c
 * (400-line rule). 3DS only. */

/* L with the fishing rod in hand: cast it, or reel it in. A catch drops at
 * the player's feet (into d) with XP_FISH experience (xp.h), and a reel-in
 * wears the rod a use, in a survival world. False, doing nothing, if the
 * rod is not in hand. */
bool survive_fish_use(const SurviveParts *sp, Dropped *d);

/* fxi-: true when the bobber is out and the rod in hand, so L reels it
 * in (survive_fish_use()) before it opens a door, gate or chest. */
bool survive_fish_reels_first(const SurviveParts *sp);

/* The bobber over dt seconds: a splash (sound and drops) as it lands in
 * water and as a fish bites. Put away if the rod leaves the hand or the
 * player dies. */
void survive_fish_step(const SurviveParts *sp, float dt);

/* Draw the bobber and its line (as survive_draw()). */
void survive_fish_draw(const SurviveParts *sp, const Mat4 *mvp);

/* Free their vertices. */
void survive_fish_exit(void);

#endif
