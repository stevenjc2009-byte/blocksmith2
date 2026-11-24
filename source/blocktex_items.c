#include "blocktex_internal.h"

/* The items' icons from row 5-06 on (item.h), drawn in code like the
 * tiles: never on a block, see-through round them (alpha 0) like the apple
 * and the plants. Kept apart from blocktex.c and blocktex_trees.c only for
 * their length. */

#define CLEAR 0x00000000u /* a cut-out texel: alpha 0 */

/* A stick: a thin brown rod from the bottom left to the top right, lit on
 * its upper side, its grain a little uneven. */
static uint32_t stick(int x, int y)
{
    int across = x + y - 15; /* -1: the lit side, 0: the middle, 1: the shade */
    int along = x - y;       /* -9 at the bottom-left end, 9 at the top-right */
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 91), 6);

    if (across < -1 || across > 1 || along < -9 || along > 9)
        return CLEAR;
    if (across < 0)
        return rgb(150 + d, 116 + d, 62 + d / 2);
    if (across == 0)
        return rgb(112 + d, 84 + d, 44 + d / 2);
    return rgb(76 + d, 56 + d, 26 + d / 2);
}

uint32_t blocktex_item_texel(int tile, int x, int y)
{
    switch (tile) {
    case TILE_STICK: return stick(x, y);
    default:         return rgb(255, 0, 255);
    }
}
