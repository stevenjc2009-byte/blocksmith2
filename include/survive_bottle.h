#ifndef SURVIVE_BOTTLE_H
#define SURVIVE_BOTTLE_H

#include <stdbool.h>

#include "dropped.h"
#include "survive.h"

/* ITM-20: the glass bottle in the game (item_bottle.h): the 3DS glue,
 * split from survive.c (400-line rule). 3DS only. */

/* L with a glass bottle in hand: aim it (bottle_aim()) and fill it at a
 * water source (bottle_fill()), a full bottle with no room dropping into d,
 * with a splash. True if a bottle was in hand (L then does nothing else,
 * even when nothing filled); false, doing nothing, with none. */
bool survive_bottle_use(const SurviveParts *sp, Dropped *d);

#endif
