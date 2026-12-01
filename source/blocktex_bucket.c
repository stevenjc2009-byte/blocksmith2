#include "blocktex_internal.h"

/* bkt- group: the three buckets' icons (TILE_EMPTY_BUCKET ..
 * TILE_LAVA_BUCKET), drawn in code like the other items: an iron pail
 * with a handle over it, seen a little from above so its mouth shows,
 * dark inside when empty, blue with water, orange with lava. Cut out:
 * every texel is solid or clear. */

#define CLEAR 0x00000000u /* a cut-out texel: alpha 0 */

/* The pail, row 0 at the top: # handle, O outline, c the mouth (empty,
 * water or lava), H the lit side, l the iron, S the shaded side. */
static const char k_pail[16][17] = {
    "................",
    ".....######.....",
    "....#......#....",
    "...#........#...",
    "..#..........#..",
    ".OOOOOOOOOOOOOO.",
    ".OccccccccccccO.",
    ".OccccccccccccO.",
    "..OHllllllllSO..",
    "..OHllllllllSO..",
    "..OHllllllllSO..",
    "...OHllllllSO...",
    "...OHllllllSO...",
    "...OHllllllSO...",
    "....OOOOOOOO....",
    "................",
};

/* What the mouth shows at (x, y) for tile. */
static uint32_t mouth(int tile, int x, int y)
{
    uint32_t h = hash3((uint32_t)x, (uint32_t)y, (uint32_t)tile);

    if (tile == TILE_WATER_BUCKET)
        return y == 6 && (h & 3) == 0 ? rgb(120, 170, 250) : rgb(44 + wobble(h, 6), 86 + wobble(h, 8), 214);
    if (tile == TILE_LAVA_BUCKET)
        return (h & 3) == 0 ? rgb(255, 214, 70) : rgb(232 + wobble(h, 10), 104 + wobble(h, 16), 16);
    return y == 6 ? rgb(52, 52, 58) : rgb(30, 30, 34); /* empty: the dark inside */
}

uint32_t blocktex_bucket_texel(int tile, int x, int y)
{
    uint32_t h = hash3((uint32_t)x, (uint32_t)y, 0xB0C3u);

    if (x < 0 || x > 15 || y < 0 || y > 15)
        return CLEAR;
    switch (k_pail[y][x]) {
    case '#':
        return rgb(84, 84, 92);
    case 'O':
        return rgb(38, 38, 44);
    case 'c':
        return mouth(tile, x, y);
    case 'H':
        return rgb(236, 236, 242);
    case 'l':
        return rgb(188 + wobble(h, 6), 188 + wobble(h, 6), 196 + wobble(h, 6));
    case 'S':
        return rgb(118, 118, 128);
    default:
        return CLEAR;
    }
}
