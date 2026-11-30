#ifndef SURVIVE_RIDE_H
#define SURVIVE_RIDE_H

#include <stdbool.h>
#include <stdint.h>

#include "dropped.h"
#include "mat4.h"
#include "ride.h"
#include "survive.h"

/* Boats and minecarts in the game (roadmap row 6-06c, ride.h): the 3DS
 * glue, split from survive.c (400-line rule). 3DS only. */

/* Riding: D-pad Down gets out; otherwise the circle pad drives the vehicle
 * (ride_controls()), a boat turning the camera with it, and the player
 * sits in it. True while riding, and on the frame the player gets out, so
 * the caller neither walks the player nor reads the D-pad for sneaking. */
bool survive_ride(const SurviveParts *sp, float dt);

/* R and L on vehicles, the player alive, before survive_hands() does
 * anything else: R hits the vehicle looked at (nearer than any block or
 * animal), RIDE_HITS breaking it (in a survival world its item drops, into
 * d); L gets in the one looked at, or puts down the boat or minecart in
 * the hand (using one up in a survival world). True if R is held on a
 * vehicle or L was used, so the rest is left alone. */
bool survive_ride_hands(const SurviveParts *sp, Dropped *d, uint32_t down, uint32_t held);

/* The vehicles nobody rides move on dt seconds; their light is kept up;
 * a dead player is got out. */
void survive_ride_step(const SurviveParts *sp, float dt);

/* Is the player in a vehicle? */
bool survive_riding(void);

/* RESPAWN: out of any vehicle (it stays where it was). */
void survive_ride_respawn(void);

/* Draw the vehicles (as survive_draw()). */
void survive_ride_draw(const SurviveParts *sp, const Mat4 *mvp);

/* Free their vertex memory. */
void survive_ride_exit(void);

/* The world's vehicles, for loading and saving them (savebg.h). */
Rides *survive_rides(void);

#endif
