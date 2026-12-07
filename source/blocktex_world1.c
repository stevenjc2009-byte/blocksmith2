#include "blocktex_internal.h"

/* The opt/world1 picks' icons (world1_tiles.h), my own pixel art worked out
 * texel by texel. */

#define CLEAR 0x00000000u

/* WORLD-3: a snowball: a round ball, lit at its top left, a pale blue
 * shade low on its right and a darker rim, the corners clear. */
static uint32_t snowball(int x, int y)
{
    int dx = 2 * x - 15, dy = 2 * y - 15, d2 = dx * dx + dy * dy;
    int n = (int)((((unsigned)x * 73u ^ (unsigned)y * 151u) * 2654435761u >> 28) % 5u) - 2; /* -2 .. +2 */

    if (d2 > 11 * 11)
        return CLEAR;
    if (d2 > 9 * 9)
        return rgb(150, 168, 196); /* the rim */
    if ((dx + 4) * (dx + 4) + (dy + 4) * (dy + 4) <= 3 * 3)
        return rgb(255, 255, 255); /* where the light catches it */
    if (dx + dy > 6)
        return rgb(196 + 3 * n, 214 + 3 * n, 236 + 2 * n); /* its shaded side */
    return rgb(236 + 3 * n, 242 + 3 * n, 250);
}

/* WORLD-5: a saddle seen from the side: a seat dipping in the middle,
 * high at the back, a strap and a stirrup hanging under it. */
static uint32_t saddle(int x, int y)
{
    int n = (int)((((unsigned)x * 37u ^ (unsigned)y * 101u) * 2654435761u >> 28) % 3u) - 1; /* -1 .. +1 */
    int top = x <= 3 ? 3 + x / 2 : x >= 12 ? 5 : 6; /* the seat's top: the back high, the front a little */

    if (x >= 2 && x <= 13 && y >= top && y <= 8)
        return y == top ? rgb(150 + 6 * n, 92, 50) : rgb(112 + 6 * n, 64 + 3 * n, 32); /* leather, lit on top */
    if (x >= 7 && x <= 8 && y > 8 && y <= 12)
        return rgb(84, 50, 26); /* the strap */
    if (y >= 12 && y <= 14 && x >= 6 && x <= 9 && (y == 14 || x == 6 || x == 9))
        return rgb(176, 176, 184); /* the iron stirrup */
    return CLEAR;
}

/* WORLD-5: a rabbit's leg, raw (pink) or cooked (brown): a meaty oval
 * leaning up to the right, a bone end at its top right. */
static uint32_t rabbit_leg(int x, int y, bool cooked)
{
    int u = x - y, v = x + y - 15, n = (int)((((unsigned)x * 59u ^ (unsigned)y * 197u) * 2654435761u >> 28) % 5u) - 2;

    if (x >= 11 && x <= 13 && y >= 2 && y <= 4)
        return rgb(236, 228, 210); /* the bone */
    if (u * u * 3 + v * v > 120 || x > 12 || y < 3)
        return CLEAR;
    if (u * u * 3 + v * v > 84)
        return cooked ? rgb(92, 52, 26) : rgb(178, 88, 92); /* the edge */
    return cooked ? rgb(150 + 4 * n, 92 + 3 * n, 48) : rgb(232 + 3 * n, 150 + 4 * n, 150 + 3 * n);
}

uint32_t blocktex_world1_texel(int tile, int x, int y)
{
    if (tile < TILE_W1_FIRST || tile >= TILE_W1_END || x < 0 || x > 15 || y < 0 || y > 15)
        return CLEAR;
    switch (tile) {
    case TILE_SNOWBALL: return snowball(x, y);
    case TILE_SADDLE:   return saddle(x, y);
    case TILE_RAW_RABBIT:    return rabbit_leg(x, y, false);
    case TILE_COOKED_RABBIT: return rabbit_leg(x, y, true);
    default:            return CLEAR;
    }
}
