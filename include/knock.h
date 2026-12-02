#ifndef KNOCK_H
#define KNOCK_H

#include <stdint.h>

#include <stdbool.h>

#include "creature.h"
#include "net_msg.h"

/* mp-: a monster's hit on a server pushes the player away from it, as
 * well as up: the server works out which way (knock_from(), NetHurt's kx,
 * kz), the game adds the push to the walk and it dies away over a
 * fraction of a second (about KNOCK_SPEED / KNOCK_DECAY blocks in all).
 * Pure C, so the PC tests run it. */

#define KNOCK_ONE (NET_POS_ONE / 4) /* NetHurt kx, kz: this to a block a second */
#define KNOCK_SPEED 4.0f /* blocks a second, at first */
#define KNOCK_DECAY 8.0f /* a second: the push falls by this much of itself */
#define KNOCK_STILL 0.05f /* blocks a second: below this it has gone */

typedef struct {
    float vx, vz; /* blocks a second */
} Knock;

/* NetHurt's kx, kz for a player at (px, pz) hit by a monster at (fx, fz):
 * away from it at KNOCK_SPEED (straight on top of it: along +x). */
void knock_from(float fx, float fz, float px, float pz, int8_t *kx, int8_t *kz);

/* A hit: the push is (kx, kz) / KNOCK_ONE blocks a second. */
void knock_hit(Knock *k, int8_t kx, int8_t kz);

/* The walk (*vx, *vz, blocks a second) with the push added for the next
 * dt seconds; the push dies away. */
void knock_walk(Knock *k, float *vx, float *vz, float dt);

/* Single player: the monster foe (1 + its index in cs, Creatures.owner_foe)
 * hit the player at (px, pz) for hurt half hearts: the same push away from
 * it as the server's (knock_from + knock_hit). hurt 0 or no foe: none. */
void knock_strike(Knock *k, int hurt, int foe, const Creatures *cs, float px, float pz);

/* The push goes while the player is dead (it does not wait to be walked). */
void knock_dead(Knock *k, bool dead);

#endif
