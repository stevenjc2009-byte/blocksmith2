#ifndef WILD_H
#define WILD_H

#include <stdbool.h>
#include <stdint.h>

#include "creature.h"
#include "player.h"
#include "world.h"

/* WORLD-5: more animals. Horses in the plains and savanna, ridden once a
 * saddle is on; rabbits where the ground is snow or sand; fish in the
 * water near the player, as the squid (creature_squid.h). Their kinds come
 * after the brute (creature.h), so no saved kind moves.
 *
 * Horses come in chunks with no other group: one in WILD_HORSE_ONE_IN of
 * those whose group column is plains or savanna. Rabbits are the groups
 * (creature_group()) whose column is snowy or desert, which made nothing
 * before (no grass there). Fish groups come in chunks with no squid group,
 * one in WILD_FISH_ONE_IN. */

#define WILD_HORSE_ONE_IN 12
#define WILD_FISH_ONE_IN 4
#define WILD_FISH_MAX 8          /* live fish at most, as CREATURE_SQUID_MAX */
#define WILD_HORSE_HEALTH 16
#define WILD_RABBIT_HEALTH 3
#define WILD_FISH_HEALTH 3
#define WILD_RABBIT_HOP 5.0f     /* blocks a second up: a rabbit walking hops */
#define WILD_HORSE_SPEED 7.0f    /* blocks a second, ridden, the pad full up */
#define WILD_HORSE_TURN 2.5f     /* radians a second, the pad full over */
#define WILD_HORSE_SEAT 1.05f    /* the rider's feet over the horse's */
#define WILD_HORSE_JUMP 9.5f     /* blocks a second up: clears a block (CREATURE_HOP_SPEED's) */

/* Is kind a swimmer (the squid or a fish): floats, swims, dries out? */
bool creature_swims(int kind);

/* The kind of a group made at a column of biome: CREATURE_RABBIT for a
 * snowy or desert biome, else kind as it was. */
int wild_group_kind(int kind, int biome);

/* The horse group of chunk (cx, cz) when it has no other group: how many
 * (0, or CREATURE_GROUP_MIN to CREATURE_GROUP_MAX) and its column, as
 * creature_group(); biome is not looked at here. */
int wild_horse_group(uint32_t seed, int cx, int cz, int *mx, int *mz);

/* The group of chunk (cx, cz) of w (loaded): creature_group()'s, a
 * rabbit's where its column is snowy or desert; else a horse group where
 * its column is plains or savanna; else none (0). */
int wild_chunk_group(const World *w, int cx, int cz, int *kind, int *mx, int *mz);

/* Can kind stand on block when it is made? Grass for all; snowy grass and
 * sand too for a rabbit. */
bool wild_ground_ok(int kind, int block);

/* A fish group in chunk (cx, cz), as creature_squid_group(). */
int wild_fish_group(uint32_t seed, int cx, int cz, int *mx, int *mz);

/* How many fish are live. */
int wild_fishes(const Creatures *cs);

/* Make chunk (cx, cz)'s fish in w, as creature_squid_make() makes squid,
 * up to WILD_FISH_MAX live. Returns how many were made. */
int wild_fish_make(Creatures *cs, const World *w, int cx, int cz);

/* Once a frame, as creature_squids_keep(): fish far from the player (px,
 * pz) go, and one chunk round it is looked at for a group to make. */
int wild_fish_keep(Creatures *cs, const World *w, float px, float pz);

/* A rabbit walking on the ground hops (each step). */
void wild_rabbit_hop(Creature *c, const World *w);

/* L on a horse with item in the hand: a saddle goes on one without one
 * (true: the saddle is spent); else false. */
bool horse_saddle(Creature *c, int item);

/* Can a player get on c (a saddled horse nobody rides)? */
bool horse_rideable(const Creature *c);

/* The ridden horse c, the pad's up and right (-1 to 1): turns it, pushes it
 * the way it faces at WILD_HORSE_SPEED, and jumps it at a block in its way
 * when on the ground. */
void horse_ride(Creature *c, const World *w, float up, float right, float dt);

/* The camera yaw (camera.h) that looks the way horse c faces. */
float horse_view_yaw(const Creature *c);

/* Sit p on horse c: feet WILD_HORSE_SEAT over the horse's, still. */
void horse_seat(const Creature *c, Player *p);

/* Get p off horse c: stood beside it where p fits (its sides, front,
 * back, then a block up), else on its back's height where it stands. */
void horse_get_off(Creature *c, const World *w, Player *p);

/* What a killed horse drops besides its meat: the saddle if it had one. */
int horse_saddle_drop(const Creature *c);

#endif
