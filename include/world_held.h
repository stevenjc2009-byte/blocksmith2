#ifndef WORLD_HELD_H
#define WORLD_HELD_H

#include "world.h"

/* bugs-2 (12-02): changed chunks the store refused (a full card), kept in
 * memory until they can be saved; world.c's own, split out of it.
 * world_held() is in world.h. */

/* Hold a copy of s's chunk (world_held.c says what goes when it is full). */
void world_hold(World *w, const WorldSlot *s);

/* Hand this dimension's held chunks to the store again: how many are left. */
int world_held_retry(World *w);

/* Take the held copy of (cx, cz), if any, into c. */
bool world_held_take(World *w, Chunk *c, int cx, int cz);

/* Let go of every held chunk. */
void world_held_clear(World *w);

#endif
