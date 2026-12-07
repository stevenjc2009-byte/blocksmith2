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

uint32_t blocktex_world1_texel(int tile, int x, int y)
{
    if (tile < TILE_W1_FIRST || tile >= TILE_W1_END || x < 0 || x > 15 || y < 0 || y > 15)
        return CLEAR;
    switch (tile) {
    case TILE_SNOWBALL: return snowball(x, y);
    default:            return CLEAR;
    }
}
