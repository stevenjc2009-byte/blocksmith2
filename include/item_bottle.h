#ifndef ITEM_BOTTLE_H
#define ITEM_BOTTLE_H

#include <stdbool.h>

#include "bag.h"
#include "dropped.h"
#include "gamemode.h"
#include "hotbar.h"
#include "player.h"
#include "raycast.h"
#include "world.h"

/* ITM-20: the glass bottle. Three glass blocks in a V make three bottles
 * (item.h's ITEM_GLASS_BOTTLE). L with one at a water source takes up a
 * bottle of water (ITEM_WATER_BOTTLE) and leaves the source where it is;
 * drinking it (use.c's use_food(), item_more.h) fills one food point and
 * gives the empty bottle back. Flowing and falling water, lava and every
 * other block give nothing. Pure C, no 3DS calls: survive_bottle.c is the
 * glue. */

/* The bottle's ray from (ox, oy, oz) along (dx, dy, dz), RAY_REACH long:
 * through flowing water and lava, stopping at a source of either
 * (raycast_fluid()). False if nothing is in reach. */
bool bottle_aim(const World *w, float ox, float oy, float oz, float dx, float dy, float dz,
                RayHit *hit);

/* L with the chosen slot's glass bottle at hit (bottle_aim()), the player p.
 * If the cell is a water source: in a survival world one bottle of a stack
 * fills (the rest stay) and the water bottle goes into the hotbar or bag
 * (item_give_n()), or drops at p's feet with no room; a bottle alone fills
 * where it is; in a creative world the empty bottle stays and one water
 * bottle goes into the first empty hotbar slot if none holds one yet. True
 * if it filled; for false nothing changed (no bottle in hand, no source). */
bool bottle_fill(const World *w, const RayHit *hit, Hotbar *hb, Bag *bag, Dropped *d,
                 const GameRules *r, const Player *p);

#endif
