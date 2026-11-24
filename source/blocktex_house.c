#include "blocktex_internal.h"

/* The tiles of row 5-10's blocks (kickoff P-5), drawn in code like the
 * rest: glass, the ladder, the door and the bed. */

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

/* The bed's blanket: red wool, darker down both long edges (columns 0
 * and 15) where it turns over the sides. */
static uint32_t blanket(int x, int y)
{
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 115), 8);

    if (x == 0 || x == 15)
        d -= 26;
    return rgb(172 + d, 36 + d / 2, 40 + d / 2);
}

/* The white sheet and pillow, a little warm. */
static uint32_t sheet(int x, int y, int lift)
{
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 116), 5) + lift;

    return rgb(216 + d, 212 + d, 202 + d);
}

/* The foot's top: all blanket, its last row (the foot end) folded under,
 * darker. */
static uint32_t bed_top_foot(int x, int y)
{
    return blanket(y == 15 ? 0 : x, y);
}

/* The head's top: the pillow (columns 2-13, rows 1-6, edged darker) on
 * the sheet at the far end (rows 0-7), the sheet turned down over the
 * blanket (rows 8-9), then the blanket (rows 10-15). */
static uint32_t bed_top_head(int x, int y)
{
    if (y >= 1 && y <= 6 && x >= 2 && x <= 13)
        return sheet(x, y, (y == 1 || y == 6 || x == 2 || x == 13) ? 4 : 22);
    if (y <= 9)
        return sheet(x, y, y >= 8 ? 12 : 0);
    return blanket(x, y);
}

/* A side (rows 7-15; above that clear, the bed being 9/16 high): the
 * blanket hanging over (rows 7-10), the sheet's edge (row 11), and the
 * oak frame (rows 12-15). */
static uint32_t bed_side(int x, int y)
{
    if (y < 7)
        return CLEAR;
    if (y <= 10)
        return blanket(y == 7 ? 1 : x, y);
    if (y == 11)
        return sheet(x, y, 0);
    return door_wood(x, y, 1, 117);
}

/* The whole bed from the side for the hotbar: the pillow standing up at
 * its head end (left), blanket, sheet, frame, and a leg at each end. */
static uint32_t bed_icon(int x, int y)
{
    if (y >= 6 && y <= 7)
        return x >= 1 && x <= 4 ? sheet(x, y, 22) : CLEAR;
    if (y >= 8 && y <= 10)
        return x <= 4 ? sheet(x, y, 8) : blanket(x == 15 ? 15 : 1, y);
    if (y == 11)
        return sheet(x, y, 0);
    if (y >= 12 && y <= 13)
        return door_wood(x, y, 1, 118);
    if (y >= 14)
        return x <= 1 || x >= 14 ? door_wood(x, y, 1, 118) : CLEAR;
    return CLEAR;
}

uint32_t blocktex_house_texel(int tile, int x, int y)
{
    switch (tile) {
    case TILE_GLASS: return glass(x, y);
    case TILE_LADDER: return ladder(x, y);
    case TILE_DOOR_LOW: return door_low(x, y);
    case TILE_DOOR_TOP: return door_top(x, y);
    case TILE_DOOR_ICON: return door_icon(x, y);
    case TILE_BED_TOP_FOOT: return bed_top_foot(x, y);
    case TILE_BED_TOP_HEAD: return bed_top_head(x, y);
    case TILE_BED_SIDE: return bed_side(x, y);
    case TILE_BED_ICON: return bed_icon(x, y);
    default:         return rgb(255, 0, 255);
    }
}
