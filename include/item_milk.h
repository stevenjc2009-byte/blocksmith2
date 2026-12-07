#ifndef ITEM_MILK_H
#define ITEM_MILK_H

#include <stdbool.h>

#include "bag.h"
#include "creature.h"
#include "dropped.h"
#include "gamemode.h"
#include "hotbar.h"
#include "player.h"

/* ITM-6: milk. L with an empty bucket (ITEM_BUCKET) on a cow (c, a live
 * CREATURE_COW) fills one bucket with milk (ITEM_MILK_BUCKET). In a survival
 * world one bucket of a stack fills (the rest stay) and the milk goes into the
 * hotbar or bag (item_give_n()), or drops at p's feet with no room; a bucket
 * alone fills where it is. In a creative world the empty bucket stays and one
 * milk goes into the first empty hotbar slot if none holds one yet. Drinking
 * it (use.c's use_food()) gives the empty bucket back. True if it milked; for
 * false nothing changed (another animal, another held item). Pure C, no 3DS
 * calls: survive_pet.c's neighbour survive_milk.c is the glue. */
bool milk_use(const Creature *c, Hotbar *hb, Bag *bag, Dropped *d, const GameRules *r,
              const Player *p);

#endif
