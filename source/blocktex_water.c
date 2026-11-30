#include <math.h>

#include "blocktex_internal.h"
#include "water_anim.h"

/* Overnight 11-30: water. The pictures of still and flowing water
 * (water_anim.h), drawn in code like every other tile. */

/* One sixteenth of a turn, in radians: a wave a whole number of these a
 * texel goes round a whole number of times across the tile, so tiles side
 * by side join; a whole number a picture, and it loops. */
#define TURN (6.2831853f / 16.0f)

/* Blue, made lighter by `up` (a crest) or darker (a trough), with each
 * texel's own grain d; BLOCKTEX_WATER_ALPHA solid. */
static uint32_t water_rgb(int up, int d, int r, int g, int b)
{
    return (rgb(r + d + up * 3 / 4, g + d + up, b + d + up * 3 / 4) & ~0xFFu) |
           BLOCKTEX_WATER_ALPHA;
}

/* Still water: row 4-01's blue with the same grain, and soft lighter
 * ripples that shimmer. Three waves cross the tile at different slants and
 * drift different ways; where they add up high is a crest, low a trough,
 * in four steps, so it stays blocky like the rest. */
uint32_t blocktex_water_still_texel(int frame, int x, int y)
{
    int f = frame & (WATER_ANIM_FRAMES - 1), up;
    float s = sinf(TURN * (float)(x + 2 * y + f)) +
              0.8f * sinf(TURN * (float)(3 * x - y - 2 * f)) +
              0.6f * sinf(TURN * (float)(-2 * x + 3 * y + f));

    up = s > 1.3f ? 26 : s > 0.5f ? 12 : s > -0.8f ? 0 : -8; /* crest, its edge, water, trough */
    return water_rgb(up, wobble(hash3((uint32_t)x, (uint32_t)y, 10), 5), 46, 98, 196);
}

/* Flowing water: a little lighter, with two pale streaks down each column
 * (where they start and how long, from the column's hash), brightest at
 * their lower end, the way they run. The whole pattern, grain and all,
 * slides down one row a picture. */
uint32_t blocktex_water_flow_texel(int frame, int x, int y)
{
    int row = (y - frame) & (BLOCKTEX_TILE - 1); /* the row of the pattern here now */
    uint32_t col = hash3((uint32_t)x, 0, 40);
    int start = (int)(col % BLOCKTEX_TILE), len = 3 + (int)((col >> 8) % 4);
    int a = (row - start) & (BLOCKTEX_TILE - 1), b = (row - start - 8) & (BLOCKTEX_TILE - 1);
    int up = a < len ? (a == len - 1 ? 30 : 16) : b < len - 1 ? 10 : 0;
    int d = wobble(hash3((uint32_t)x, (uint32_t)row, 41), 4) + wobble(col >> 16, 3);

    return water_rgb(up, d, 50, 104, 200);
}
