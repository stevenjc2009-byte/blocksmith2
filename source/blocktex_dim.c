#include "blocktex_internal.h"

/* DIM-17's icons (dim_tiles.h), my own pixel art worked out texel by
 * texel: the underworld's ember seeds and ember wheat, wheat's shapes in
 * the colours of the underworld's glow. */

#define CLEAR 0x00000000u

/* A few seeds scattered over the tile, each a small dark-edged ember. */
static uint32_t seeds(int x, int y)
{
    static const int k_at[5][2] = { { 4, 5 }, { 9, 3 }, { 11, 9 }, { 5, 11 }, { 8, 7 } };
    int i;

    for (i = 0; i < 5; i++) {
        int dx = x - k_at[i][0], dy = y - k_at[i][1];

        if (dx >= 0 && dx <= 1 && dy >= 0 && dy <= 2)
            return dy == 0 ? rgb(255, 196, 90) : dx == 1 ? rgb(150, 50, 24) : rgb(226, 104, 40);
    }
    return CLEAR;
}

/* A sheaf: stalks rising from a band near the bottom, ears at the top
 * glowing orange to yellow. */
static uint32_t wheat(int x, int y)
{
    int n = (int)((((unsigned)x * 41u ^ (unsigned)y * 173u) * 2654435761u >> 28) % 5u) - 2; /* -2 .. +2 */

    if (y >= 10 && y <= 11 && x >= 5 && x <= 10)
        return rgb(120, 40, 20); /* the band */
    if (y >= 12 && y <= 14 && x >= 4 && x <= 11 && (x + y) % 2 == 0)
        return rgb(176, 84, 36); /* the stalks' cut ends */
    if (y >= 6 && y <= 13 && x >= 5 && x <= 10 && x % 2 == 1)
        return rgb(196 + 4 * n, 90, 32); /* stalks */
    if (y >= 1 && y <= 6 && x >= 3 && x <= 12 && (x + (y > 3)) % 2 == 0)
        return y <= 2 ? rgb(255, 220, 110) : rgb(246 + 2 * n, 150 + 6 * n, 50); /* the ears */
    return CLEAR;
}

uint32_t blocktex_dim_texel(int tile, int x, int y)
{
    if (tile < TILE_DIM_FIRST || tile >= TILE_DIM_END || x < 0 || x > 15 || y < 0 || y > 15)
        return CLEAR;
    return tile == TILE_EMBER_SEEDS ? seeds(x, y) : wheat(x, y);
}
