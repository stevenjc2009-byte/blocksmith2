#ifndef CREATURE_SQUID_H
#define CREATURE_SQUID_H

#include <stdbool.h>
#include <stdint.h>

#include "creature.h"
#include "world.h"

/* sq- group: the squid, as Minecraft Java's: a passive water animal
 * (CREATURE_SQUID, creature.h). Plain C, no 3DS calls, so the PC tests
 * run it.
 *
 * Made in the water near the player (sq-fix: creature_squids_keep(), each
 * frame after creatures_watch(); never once a chunk, so a whole view loaded
 * at once or land made before squid were still gets them near): one chunk
 * in CREATURE_SQUID_ONE_IN, by the seed's own numbers, has a group of
 * CREATURE_GROUP_MIN to CREATURE_GROUP_MAX round a column the seed picks,
 * each in the middle of a column whose top is water at or under the sea
 * (TERRAIN_SEA, a sea or a river; ice over it does not count, so squid
 * also swim under a frozen sea) at least CREATURE_SQUID_DEPTH blocks
 * deep, its feet one block under the water's top. Never more than
 * CREATURE_SQUID_MAX live at once: past that a new one takes the place of
 * the squid farthest from it whose chunk is not loaded, or is not made.
 * One farther than CREATURE_SQUID_FAR from the player goes, as Minecraft's
 * far mobs despawn.
 *
 * In water it floats, never sinking or rising by itself, and swims slowly
 * (CREATURE_SQUID_SPEED) a way it chooses, up or down as well, or drifts
 * still, choosing again every CREATURE_THINK_MIN to CREATURE_THINK_MAX
 * seconds; it turns from anything ahead of it that is not water, and stops
 * rising at the water's top and sinking at its bottom, so it stays in the
 * water. Out of water it falls as the land animals do and lies still, and
 * as Minecraft's water animals it has CREATURE_SQUID_AIR seconds of air,
 * then takes CREATURE_SQUID_DRY_DAMAGE every CREATURE_SQUID_DRY_EVERY
 * seconds till it is back in water or dead.
 *
 * It takes CREATURE_SQUID_HEALTH to kill (creature_hit.c) and drops 1 to
 * CREATURE_MEAT_MAX ink sacs (ITEM_INK_SAC). */

#define CREATURE_SQUID_HEALTH 10
#define CREATURE_SQUID_ONE_IN 6     /* chunks with a squid group, one in this many */
#define CREATURE_SQUID_MAX 8        /* live squid at most, as MONSTER_MAX: each one costs think+step time */
#define CREATURE_SQUID_DEPTH 2      /* blocks of water a column needs */
#define CREATURE_SQUID_SPEED 0.6f   /* blocks a second */
#define CREATURE_SQUID_AIR 15.0f    /* seconds out of water before it is hurt */
#define CREATURE_SQUID_DRY_EVERY 1.0f
#define CREATURE_SQUID_DRY_DAMAGE 2
#define CREATURE_SQUID_RING 3          /* sq-fix: chunks each way round the player's the keeper looks at */
#define CREATURE_SQUID_MAKE_FAR 48.0f  /* sq-fix: blocks across, a group's column from the player at most */
#define CREATURE_SQUID_NEAR 24.0f      /* sq-fix: ... and at least, once the first look round is done */
#define CREATURE_SQUID_FAR 80.0f       /* sq-fix: blocks across: a squid farther goes */
#define CREATURE_SQUID_GROUP_ROOM 16.0f /* sq-fix: a squid this near a group's column: it is there */

/* The squid group of chunk (cx, cz) for a world of seed: how many (0, or
 * CREATURE_GROUP_MIN to CREATURE_GROUP_MAX), and the column (*mx, *mz) it
 * swims round (4 to 11 blocks into the chunk each way). */
int creature_squid_group(uint32_t seed, int cx, int cz, int *mx, int *mz);

/* Can a squid be made in column (x, z) of w: its top block water, at or
 * under TERRAIN_SEA, CREATURE_SQUID_DEPTH or more deep? If so *feet is
 * the height its feet go at. */
bool creature_squid_spot(const World *w, int x, int z, float *feet);

/* How many squid are live. */
int creature_squids(const Creatures *cs);

/* Make chunk (cx, cz)'s squid in w (creature_squids_keep() calls it).
 * Returns how many were made. */
int creature_squid_make(Creatures *cs, const World *w, int cx, int cz);

/* sq-fix: keep squid near the player at (px, pz), once a frame: those
 * farther than CREATURE_SQUID_FAR go; then one chunk of the
 * (2 * CREATURE_SQUID_RING + 1) square round the player's, in turn, makes
 * its group if it is loaded, has one, its column is within
 * CREATURE_SQUID_MAKE_FAR (and, after the first look round the square,
 * CREATURE_SQUID_NEAR or more away, so none come in under the player's
 * nose) and no squid is within CREATURE_SQUID_GROUP_ROOM of it. Returns
 * how many were made. */
int creature_squids_keep(Creatures *cs, const World *w, float px, float pz);

/* creature_squids_keep() without the going: only the making (mp-: a
 * server, whose squid go only when far from every player, srv_mob.c). */
int creature_squids_near(Creatures *cs, const World *w, float px, float pz);

/* A squid chooses, swims, floats or dries for the next dt seconds
 * (creatures_think() calls it for each one in a loaded chunk). Its drying
 * may kill it: then it is no longer live. */
void creature_squid_think(Creature *c, const World *w, float dt);

#endif
