#include <math.h>
#include <stdbool.h>

#include "blocktex_internal.h"

/* Row 6-06's rail and ride tiles (blocktex.h), drawn in code like the
 * rest. The rails run up the tile (a mesh turns the tile so its top edge
 * points along the track, mesh_rail()): two steel bars over wooden ties,
 * cut out between them so the ground shows through. */

#define CLEAR 0x00000000u /* a cut-out texel: alpha 0 */

/* A steel bar's texel, lit along its near edge. */
static uint32_t steel(int x, int y, bool lit)
{
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 660), 7);

    return lit ? rgb(196 + d, 198 + d, 204 + d) : rgb(118 + d, 120 + d, 128 + d);
}

/* A tie's texel: dark wood, its grain along it. */
static uint32_t tie(int x, int y)
{
    int d = wobble(hash3((uint32_t)x / 3, (uint32_t)y, 661), 9);

    return rgb(104 + d, 74 + d, 44 + d / 2);
}

/* Straight: bars in columns 2-3 and 12-13 all the way up; a tie two rows
 * deep every four rows, from column 1 to 14. */
static uint32_t rail(int x, int y)
{
    if (x == 2 || x == 3 || x == 12 || x == 13)
        return steel(x, y, x == 2 || x == 12);
    if (x >= 1 && x <= 14 && (y % 4 == 1 || y % 4 == 2))
        return tie(x, y);
    return CLEAR;
}

/* Corner: the bars quarter circles round the tile's bottom right corner,
 * radius 13 and 3, so they meet the bottom edge at the straight rail's
 * columns and the right edge at the same rows; ties across them like
 * spokes. */
static uint32_t rail_corner(int x, int y)
{
    float px = 16.0f - ((float)x + 0.5f), py = 16.0f - ((float)y + 0.5f);
    float r = sqrtf(px * px + py * py), a = atan2f(py, px); /* 0 .. pi/2 */

    if (fabsf(r - 13.0f) <= 1.0f || fabsf(r - 3.0f) <= 1.0f)
        return steel(x, y, r > 13.0f || (r > 3.0f && r < 4.0f));
    if (r >= 1.5f && r <= 15.0f) {
        float spoke = a / 1.5707963f * 4.0f; /* four ties round the quarter */

        if (fabsf(spoke - floorf(spoke) - 0.5f) < 0.11f * (15.0f / r + 1.0f) * 0.5f)
            return tie(x, y);
    }
    return CLEAR;
}

/* The boat's icon: a wooden hull seen from the side, wide at the gunwale
 * and narrowing to the keel, darker planks along it, a seat across. */
static uint32_t boat(int x, int y)
{
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 662), 8), inset;

    if (y < 6 || y > 12)
        return CLEAR;
    inset = (y - 6) * (y - 6) / 6; /* the hull curves in toward the keel */
    if (x < 1 + inset || x > 14 - inset)
        return CLEAR;
    if (y == 6) /* the gunwale, lit */
        return rgb(168 + d, 122 + d, 74 + d / 2);
    if (y == 7 && (x == 7 || x == 8)) /* the seat's end */
        return rgb(140 + d, 100 + d, 58 + d / 2);
    if (y % 2 == 1) /* a plank seam */
        return rgb(96 + d, 66 + d, 38 + d / 2);
    return rgb(132 + d, 94 + d, 56 + d / 2);
}

/* The minecart's icon: an open grey tub, a darker rim, two black wheels
 * under it. */
static uint32_t minecart(int x, int y)
{
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 663), 7);
    int wx = x - (x < 8 ? 4 : 11), wy = y - 13;

    if (wx * wx + wy * wy <= 3) /* a wheel */
        return wx * wx + wy * wy == 0 ? rgb(90 + d, 90 + d, 96 + d) : rgb(34 + d, 34 + d, 38 + d);
    if (y < 4 || y > 11 || x < 1 || x > 14)
        return CLEAR;
    if (y == 4) /* the rim, lit */
        return rgb(176 + d, 178 + d, 186 + d);
    if (x == 1 || x == 14 || y == 11) /* the tub's edge */
        return rgb(78 + d, 80 + d, 88 + d);
    if (x % 5 == 2) /* a rivet line */
        return rgb(104 + d, 106 + d, 114 + d);
    return rgb(136 + d, 138 + d, 146 + d);
}

/* The minecart's sides: riveted grey plate, a dark rim round the edge. */
static uint32_t cart_side(int x, int y)
{
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 664), 8);

    if (x == 0 || x == 15 || y == 0 || y == 15)
        return rgb(70 + d, 72 + d, 80 + d);
    if ((x == 2 || x == 13) && (y == 2 || y == 13)) /* a rivet */
        return rgb(188 + d, 190 + d, 198 + d);
    if (y == 1) /* the plate's lit top */
        return rgb(160 + d, 162 + d, 170 + d);
    return rgb(124 + d, 126 + d, 134 + d);
}

uint32_t blocktex_ride_texel(int tile, int x, int y)
{
    switch (tile) {
    case TILE_RAIL:        return rail(x, y);
    case TILE_RAIL_CORNER: return rail_corner(x, y);
    case TILE_BOAT:        return boat(x, y);
    case TILE_MINECART:    return minecart(x, y);
    case TILE_CART_SIDE:   return cart_side(x, y);
    default:               return CLEAR;
    }
}
