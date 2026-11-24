#ifndef USE_H
#define USE_H

#include <stdbool.h>
#include <stdint.h>

#include "bag.h"
#include "gamemode.h"
#include "hotbar.h"
#include "survival.h"

/* What the hand does with items in a survival world (roadmap row 5-04),
 * and what respawning takes: the rules survive.c (3DS) follows round R, L
 * and RESPAWN. Pure C, no 3DS calls, so the PC tests run it. */

/* R broke block (x, y, z) of the world with this seed (BLOCK_AIR: nothing
 * broke). In a survival world, oak and dark oak leaves sometimes drop an
 * apple (item.h), which goes into the first empty slot, the hotbar's
 * before the bag's; with every slot full it is lost. True if one was
 * given. A creative world gets nothing. */
bool use_broke(Hotbar *hb, Bag *bag, const GameRules *r, uint32_t seed, int x, int y, int z,
               int block);

/* L, with the chosen slot holding food: eaten if the player is alive in a
 * survival world and not full, which empties the slot. True whenever the
 * slot holds food, eaten or not, so L puts nothing in the world; false
 * for a block or an empty slot, which L places as before. */
bool use_food(Hotbar *hb, Survival *s, const GameRules *r);

/* RESPAWN, the player stood again at y: under the NORMAL death rule every
 * slot is emptied (item.h: there are no dropped items to pick up yet);
 * KEEP ITEMS keeps them. Health and food are full again. */
void use_respawn(Hotbar *hb, Bag *bag, Survival *s, const GameRules *r, float y);

#endif
