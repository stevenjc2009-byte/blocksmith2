#ifndef BUCKET_H
#define BUCKET_H

#include <stdbool.h>

#include "bag.h"
#include "dropped.h"
#include "gamemode.h"
#include "hotbar.h"
#include "player.h"
#include "raycast.h"
#include "world.h"

/* bkt- group: buckets, as Minecraft's (item.h's ITEM_BUCKET,
 * ITEM_WATER_BUCKET, ITEM_LAVA_BUCKET). L with an empty bucket takes up
 * the water or lava source aimed at (never flowing or falling water or
 * lava) and the bucket holds it; L with a full one pours a source out,
 * which water_flow.h then spreads (world_set() wakes it, as for any
 * block) and where lava and water meet hardens by its rules. Pure C, no
 * 3DS calls, so the PC tests run it; survive_bucket.c is the 3DS glue. */

#define BUCKET_STACK 16 /* empty buckets a slot holds, as Minecraft's; a full one is alone */

/* What bucket_use() did. */
enum { BUCKET_NONE, BUCKET_TOOK, BUCKET_POURED };

/* Is id one of the three buckets? */
bool bucket_is(int id);

/* The full bucket that takes up block b: ITEM_WATER_BUCKET for a water
 * source (BLOCK_WATER), ITEM_LAVA_BUCKET for a lava one (BLOCK_LAVA);
 * BLOCK_AIR for anything else, flowing or falling water and lava too. */
int bucket_of(int b);

/* The source full bucket id pours (bucket_of()'s other way round);
 * BLOCK_AIR for the empty bucket or anything not a bucket. */
int bucket_fluid(int id);

/* The ray of bucket id from (ox, oy, oz) along (dx, dy, dz), RAY_REACH
 * long (raycast_fluid()): an empty bucket's stops at a source, past
 * flowing water and lava; a full one's goes through its own fluid, so it
 * pours onto what is under it, and stops at the other, so it pours beside
 * it (and the two meet). False if nothing is in reach, or id is no
 * bucket. */
bool bucket_aim(const World *w, int id, float ox, float oy, float oz, float dx, float dy, float dz,
                RayHit *hit);

/* L with the chosen slot's bucket, aimed at hit (bucket_aim()), the player
 * p. Empty: a source at the hit cell is taken up (the cell air) and the
 * bucket full; in a survival world one bucket of a stack fills (the rest
 * stay) and the full one goes into the hotbar or bag (item_give_n()), or
 * drops at p's feet with no room; in a creative world the empty bucket
 * stays and a full one goes into the first empty hotbar slot if none
 * holds one yet. Full: a source goes in the cell the hit face opens onto
 * (place_spot()), or the hit cell for a plant that is not a crop (as
 * place_block()), if that holds air or its own fluid, is in the world and
 * in a loaded chunk, and, for lava, does not overlap p (lava is solid
 * here); in a survival world the bucket is then empty, in a creative one
 * it stays full. Returns what it did, with the cell changed in at[]; for
 * BUCKET_NONE nothing changed. */
int bucket_use(World *w, Hotbar *hb, Bag *bag, Dropped *d, const GameRules *r, const Player *p,
               const RayHit *hit, int at[3]);

#endif
