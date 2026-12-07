#include "item_more.h"

#include "blocktex.h"

bool item_more_is(int id)
{
    return id >= ITEM_GOLD_NUGGET && id < ITEM_END;
}

int item_more_tile(int id)
{
    switch (id) {
    case ITEM_GOLD_NUGGET: return TILE_GOLD_NUGGET; /* ITM-23 */
    default:               return -1;
    }
}
