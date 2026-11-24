#include "blocktex_internal.h"

/* The tiles of row 5-10's blocks (kickoff P-5), drawn in code like the
 * rest: so far glass and the ladder. */

#define CLEAR 0x00000000u /* a see-through texel: alpha 0, which the alpha test drops */

/* Glass: a pale frame round the edge, lit along the top and the left and
 * darker along the bottom and the right, and three short glints across it
 * (two near the top left corner, one near the bottom right); clear between. */
static uint32_t glass(int x, int y)
{
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 111), 4);

    if (y == 0 || x == 0)
        return rgb(222 + d, 238 + d, 242 + d);
    if (y == 15 || x == 15)
        return rgb(168 + d, 194 + d, 202 + d);
    if ((x + y == 6 && x >= 2 && x <= 4) || (x + y == 9 && x >= 3 && x <= 6) ||
        (x + y == 22 && x >= 10 && x <= 12))
        return rgb(236, 246, 248);
    return CLEAR;
}

/* The ladder: two upright rails (columns 2-3 and 12-13) and four rungs
 * across between them (rows 1-2, 5-6, 9-10, 13-14), in oak, lit on the
 * left of a rail and the top of a rung; clear everywhere else. */
static uint32_t ladder(int x, int y)
{
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 112), 6);
    int rail = (x >= 2 && x <= 3) || (x >= 12 && x <= 13);
    int rung = x > 3 && x < 12 && (y % 4 == 1 || y % 4 == 2);

    if (rail)
        d += (x == 2 || x == 12) ? 10 : -14;
    else if (rung)
        d += y % 4 == 1 ? 8 : -16;
    else
        return CLEAR;
    return rgb(170 + d, 128 + d, 72 + d * 6 / 10);
}

uint32_t blocktex_house_texel(int tile, int x, int y)
{
    switch (tile) {
    case TILE_GLASS: return glass(x, y);
    case TILE_LADDER: return ladder(x, y);
    default:         return rgb(255, 0, 255);
    }
}
