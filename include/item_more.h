#ifndef ITEM_MORE_H
#define ITEM_MORE_H

#include <stdbool.h>
#include <stdint.h>

#include "item.h"
#include "recipe.h"

/* The v0.4.0 item picks (ITM-3 on): their ids are the last block of item.h's
 * enum, their icons item_more_tiles.h's, their recipes recipe_item.c's. Pure
 * C, no 3DS calls, so the PC tests (and the server) run it. item.c asks
 * these for what it does not know itself. */

/* Is id one of the item picks' ids? */
bool item_more_is(int id);

/* The tile of id's icon; -1 if id is not one of them. */
int item_more_tile(int id);

/* Their recipes (recipe_more.c chains them in, before the dyes'). */
int recipe_item_count(void);
const Recipe *recipe_item_at(int i);

/* What a killed animal of kind drops besides its meat and creature_extra():
 * the item (BLOCK_AIR for nothing) and how many in *count, from the
 * creature's roll. A chicken's egg (ITM-10): 0 or 1. use.c settles it. */
int item_more_drop(int kind, uint32_t roll, int *count);

#endif
