#ifndef SURVIVE_PLAY_H
#define SURVIVE_PLAY_H

#include <stdbool.h>

#include "mat4.h"
#include "survive.h"

/* PLAY-1, PLAY-2 and PLAY-3 in the game (armor.h, arrow.h, fire.h): the 3DS glue, split
 * from survive.c (400-line rule). 3DS only. */

/* L with armor in the hand puts it on (armor_wear()); L with the bow in
 * the hand fires an arrow along the crosshair, taking one ITEM_ARROW in a
 * survival world and none in a creative one, and does nothing at all
 * with nothing to shoot or while the bow cools down. online: on a server
 * the animals are the server's and it has no message for a shot, so the
 * bow does nothing there. PLAY-3: L with flint and steel lights the block
 * looked at (fire_strike()); online it is only held, the blocks being the
 * server's. False if the hand holds none of these. */
bool survive_play_use(const SurviveParts *sp, bool online);

/* The arrows over dt seconds: a hit is the hit sound, a kill's experience
 * is added (xp.h). PLAY-3: the player and the animals burn
 * (fire_player_burn(), fire_mobs()). */
void survive_play_step(const SurviveParts *sp, float dt);

/* Draw the arrows in flight and the flames (as survive_draw()). */
void survive_play_draw(const SurviveParts *sp, const Mat4 *mvp);

/* Free their vertices. */
void survive_play_exit(void);

#endif
