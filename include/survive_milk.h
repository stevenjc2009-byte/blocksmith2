#ifndef SURVIVE_MILK_H
#define SURVIVE_MILK_H

#include <stdbool.h>

#include "dropped.h"
#include "survive.h"

/* ITM-6: milk in the game (item_milk.h): the 3DS glue, split from
 * survive.c (400-line rule). 3DS only. */

/* L on animal (an index into the world's animals, or -1 for none) with an
 * empty bucket in hand: milks a cow (milk_use()), a full bucket with no room
 * dropping into d, and a splash. True if it milked, so L does nothing more. */
bool survive_milk_use(const SurviveParts *sp, Dropped *d, int animal);

/* PLAY-6 (survive_breed.c): L on animal with its food or a dye feeds or dyes
 * it (breed.h), else survive_milk_use(). True if anything was done. */
bool survive_breed_use(const SurviveParts *sp, Dropped *d, int animal);

#endif
