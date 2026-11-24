#include "blocktex_internal.h"

/* The tiles of row 5-10's blocks (kickoff P-5), drawn in code like the
 * rest: glass, the ladder and the door. */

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

/* The door: oak boards running up, darker where two meet (columns 5 and
 * 10), in a darker frame two texels wide down both sides. The lower half's
 * frame runs along its bottom too, and its iron handle is on the right
 * (columns 11-12, rows 1-2: the edge away from the hinge); the upper
 * half's frame runs along its top, round two small windows (columns 3-6
 * and 9-12, rows 3-7), clear like glass. */
static uint32_t door_wood(int x, int y, int frame, uint32_t seed)
{
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, seed), 6);

    if (frame)
        d -= 22;
    else if (x == 5 || x == 10)
        d -= 14;
    return rgb(184 + d, 144 + d, 88 + d * 6 / 10);
}

static uint32_t door_low(int x, int y)
{
    if ((x == 11 || x == 12) && (y == 1 || y == 2))
        return y == 1 ? rgb(150, 150, 156) : rgb(84, 84, 90);
    return door_wood(x, y, x <= 1 || x >= 14 || y >= 14, 113);
}

static uint32_t door_top(int x, int y)
{
    if (y >= 3 && y <= 7 && ((x >= 3 && x <= 6) || (x >= 9 && x <= 12)))
        return CLEAR;
    return door_wood(x, y, x <= 1 || x >= 14 || y <= 1, 114);
}

/* The door's own picture for the hotbar: both halves at half size, eight
 * texels wide in the middle of the tile, clear either side. */
static uint32_t door_icon(int x, int y)
{
    if (x < 4 || x > 11)
        return CLEAR;
    return y < 8 ? door_top((x - 4) * 2, y * 2) : door_low((x - 4) * 2, (y - 8) * 2);
}

uint32_t blocktex_house_texel(int tile, int x, int y)
{
    switch (tile) {
    case TILE_GLASS: return glass(x, y);
    case TILE_LADDER: return ladder(x, y);
    case TILE_DOOR_LOW: return door_low(x, y);
    case TILE_DOOR_TOP: return door_top(x, y);
    case TILE_DOOR_ICON: return door_icon(x, y);
    default:         return rgb(255, 0, 255);
    }
}
