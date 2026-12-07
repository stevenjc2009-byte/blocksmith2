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

/* The food points eating id gives (0: not food), and the health halves it
 * heals besides (0: none). ITM-7: a golden apple fills 4 and heals 8, 4 hearts,
 * eaten at a full food bar too if hurt (use.c). No regeneration: the game has no
 * timed effects. item.c's item_food() and use_food() ask these. */
#define ITEM_GOLDEN_APPLE_FOOD 4
#define ITEM_GOLDEN_APPLE_HEAL 8
#define ITEM_COOKIE_FOOD 2 /* ITM-9: a cookie */
int item_more_food(int id);
int item_more_heal(int id);

/* What a killed animal of kind drops besides its meat and creature_extra():
 * the item (BLOCK_AIR for nothing) and how many in *count, from the
 * creature's roll. A chicken's egg (ITM-10): 0 or 1. use.c settles it. */
int item_more_drop(int kind, uint32_t roll, int *count);

#endif
