#include "blocktex.h"
#include "item_art.h"

/* More of the item picks' icons (item_art.h). */

#define N (TILE_IM_END - TILE_IM_FIRST)

static const ItemArt k_art[N] = {
    [0] = { NULL, { "" } },
};

const ItemArt *item_art_c(int tile)
{
    const ItemArt *a = tile >= TILE_IM_FIRST && tile < TILE_IM_END ? &k_art[tile - TILE_IM_FIRST] : NULL;

    return a != NULL && a->pal != NULL ? a : NULL;
}
