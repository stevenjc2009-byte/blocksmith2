#ifndef SURVIVE_HORSE_H
#define SURVIVE_HORSE_H

#include <stdbool.h>

#include "survive.h"

/* WORLD-5: saddling and riding a horse in the game (wild.h): the 3DS
 * glue, split from survive.c and survive_ride.c (400-line rule). 3DS only. */

/* L on animal (an index into the world's animals, or -1): a saddle in the
 * hand goes on a horse without one (spent in a survival world); an empty
 * hand or anything else gets on a saddled one. True if it did something. */
bool survive_horse_use(const SurviveParts *sp, int animal);

/* Is the player on a horse? */
bool survive_horse_riding(void);

/* Once a frame while riding, in the player's move's place: the circle pad
 * drives the horse (up ahead, sideways turns it, the camera with it); D-pad
 * Down gets off. False when not riding (the horse gone: off it). */
bool survive_horse_ride(const SurviveParts *sp, float dt);

/* Off the horse at once, where the player is (dead, or gone to another world). */
void survive_horse_off(void);

#endif
