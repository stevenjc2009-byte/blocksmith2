#ifndef SURVIVE_LIFE_H
#define SURVIVE_LIFE_H

#include "creature.h"
#include "dropped.h"
#include "monster.h"
#include "survive.h"

/* The world's life over dt seconds, offline only (row 9-15: on a server
 * these are its): furnaces cook, drops fall, animals and monsters come,
 * think and move, and monsters hunt the player. 3DS only. */
void survive_life(const SurviveParts *sp, Dropped *dr, Creatures *cs, Monsters *ms, float dt);

/* A monster's push on the walk (*vx, *vz, blocks a second) for dt seconds
 * (knock_walk), and the push cleared (respawn, leaving the world). */
void survive_knock(float *vx, float *vz, float dt);
void survive_knock_clear(void);

#endif
