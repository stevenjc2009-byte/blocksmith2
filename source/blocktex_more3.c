#include "blocktex_internal.h"

/* The v0.4.0 blocks' plant tiles (blocktex_more2.c's default lands here),
 * cut out on a clear ground, drawn in code, my own pixel art. */

#define CLEAR 0x00000000u /* a cut-out texel: alpha 0 */

static int shade(int x, int y, uint32_t seed, int amount)
{
    return wobble(hash3((uint32_t)x, (uint32_t)y, seed), amount);
}

/* A stem down column sx from row top to the bottom, and a leaf where a
 * caller asks; the green every flower here shares. */
static uint32_t green(int x, int d)
{
    return rgb(56 + d + (x > 7 ? 8 : 0), 126 + d, 42 + d / 2);
}

static bool in_stem(int x, int y, int top)
{
    return x == 7 && y >= top;
}

/* A tulip: a cup of six petals, the two inner ones darker, two long leaves
 * rising from the foot. */
static uint32_t tulip(int x, int y)
{
    int d = shade(x, y, 600, 8);
    int lo = y == 3 ? 5 : y >= 6 ? 6 + (y - 6) : 5; /* the cup's left edge by row */
    int hi = y == 3 ? 10 : y >= 6 ? 9 - (y - 6) : 10;

    if (y >= 3 && y <= 7 && x >= lo && x <= hi) {
        if (y == 3 && (x == 7 || x == 8))
            return CLEAR; /* the notch between the tips */
        if (y >= 4 && y <= 5 && (x == 7 || x == 8))
            return rgb(160 + d, 28 + d, 62 + d); /* the inside of the cup */
        return rgb(228 + d, 60 + d, 96 + d + (x < 7 ? 14 : 0));
    }
    if (in_stem(x, y, 8))
        return green(x, d);
    if ((x == 6 && y == 14) || (x == 5 && y == 13) || (x == 4 && y == 12) || (x == 4 && y == 11))
        return green(x, d + 6); /* the left leaf */
    if ((x == 8 && y == 15) || (x == 9 && y == 14) || (x == 10 && y == 13) || (x == 11 && y == 12) || (x == 11 && y == 11))
        return green(x, d);
    return CLEAR;
}

/* An allium: a round ball of tiny purple florets on a bare stem, a blade
 * at the foot. */
static uint32_t allium(int x, int y)
{
    int d = shade(x, y, 610, 10);
    int cx = 2 * x - 15, cy = 2 * y - 9; /* doubled, from the ball's middle (7.5, 4.5) */

    if (cx * cx + cy * cy <= 9 * 9) {
        if (hash3((uint32_t)x, (uint32_t)y, 611) % 4u == 0)
            return rgb(224 + d, 186 + d, 250); /* a pale floret */
        return rgb(168 + d, 96 + d, 214 + d);
    }
    if (in_stem(x, y, 9))
        return green(x, d - 8);
    if ((x == 6 && y >= 12 && y <= 14) || (x == 5 && y == 11) || (x == 8 && y == 13) || (x == 9 && y == 12))
        return green(x, d);
    return CLEAR;
}

/* A cornflower: a small ragged blue star round a dark eye, fine leaves. */
static uint32_t cornflower(int x, int y)
{
    int d = shade(x, y, 620, 8);
    int ax = 2 * x - 15 < 0 ? 15 - 2 * x : 2 * x - 15, ay = 2 * y - 11 < 0 ? 11 - 2 * y : 2 * y - 11;

    if (ax <= 1 && ay <= 1)
        return rgb(52 + d, 34 + d, 96 + d); /* the eye */
    if (ax + ay <= 6 && !(ax == 5 && ay == 1) && !(ax == 1 && ay == 5))
        return (x + y) % 3 == 0 ? rgb(120 + d, 150 + d, 252) : rgb(66 + d, 98 + d, 226 + d);
    if (in_stem(x, y, 8))
        return green(x, d - 4);
    if ((x == 6 && y == 12) || (x == 5 && y == 11) || (x == 8 && y == 13) || (x == 9 && y == 12))
        return green(x, d);
    return CLEAR;
}

/* A sunflower: a wide head of yellow rays round a brown seeded disc, on a
 * tall stem with two big leaves. */
static uint32_t sunflower(int x, int y)
{
    int d = shade(x, y, 630, 8);
    int cx = 2 * x - 15, cy = 2 * y - 9, r2 = cx * cx + cy * cy; /* from (7.5, 4.5), doubled */

    if (r2 <= 27) { /* the disc */
        if (hash3((uint32_t)x, (uint32_t)y, 631) % 3u == 0)
            return rgb(58 + d, 34 + d, 14); /* a seed */
        return rgb(104 + d, 66 + d, 26 + d / 2);
    }
    if (r2 <= 100 && !(r2 > 80 && (x + y) % 2 == 0)) /* the rays, ragged at their tips */
        return (x + y) % 2 ? rgb(252 + d / 2, 214 + d, 28 + d / 2) : rgb(238 + d / 2, 188 + d, 18);
    if (in_stem(x, y, 10) || (x == 8 && y >= 12))
        return green(x, d - 6);
    if ((y == 12 && x >= 4 && x <= 6) || (y == 13 && x == 3) || (y == 11 && x >= 9 && x <= 11) || (y == 12 && x == 12))
        return green(x, d + 4); /* a leaf each side */
    return CLEAR;
}

/* Tall grass: blades the whole height of the cell, some bending over at the
 * top. Pale, to take the biome's grass colour as the short grass does. */
static uint32_t tall_grass(int x, int y)
{
    uint32_t h = hash3((uint32_t)x, 0, 620);
    int top = 1 + (int)(h % 5u) + (x % 4 == 1 ? 3 : 0);
    int d = shade(x, y, 621, 10);

    if (x % 5 == 4 && (h >> 8) % 2u)
        return CLEAR; /* a gap now and then */
    if (y < top)
        return CLEAR;
    return rgb(112 + d + (y - top < 3 ? 22 : 0), 172 + d + (y - top < 3 ? 22 : 0), 76 + d / 2 + (y > 12 ? -16 : 0));
}

/* A large fern: a long arching stem with pairs of leaflets, wider than the
 * small fern's and filling the cell. Grass-tinted. */
static uint32_t large_fern(int x, int y)
{
    int d = shade(x, y, 630, 8);
    int dx = x < 8 ? 7 - x : x - 8; /* 0 beside the stem .. 7 at the edge */
    int reach = y < 2 ? 0 : y < 10 ? 2 + (y - 2) * 5 / 8 : 7 - (y - 10) / 2;

    if (y >= 14 && (x == 7 || x == 8))
        return rgb(94 + d, 140 + d, 64); /* the stem's foot */
    if (y < 2)
        return (x == 7 || x == 8) && y == 1 ? rgb(130 + d, 188 + d, 90) : CLEAR;
    if (dx == 0)
        return rgb(100 + d, 150 + d, 66);
    if (dx <= reach && ((x + y) % 2 == 0 || dx <= 1))
        return rgb(116 + d + (y % 3 == 0 ? 14 : 0), 178 + d + (y % 3 == 0 ? 14 : 0), 80 + d / 2);
    return CLEAR;
}

/* A lily pad seen from above: a round leaf with a wedge cut out to one side
 * and a few pale veins out from where the wedge ends. */
static uint32_t lily_pad(int x, int y)
{
    int cx = 2 * x - 15, cy = 2 * y - 15; /* doubled, from the middle (7.5, 7.5) */
    int d = shade(x, y, 640, 8);
    int r2 = cx * cx + cy * cy;

    if (r2 > 14 * 14)
        return CLEAR;
    if (cx > 0 && cy > -3 && cy < 3 + cx / 3 - 2)
        return CLEAR; /* the notch, opening to the right */
    if (r2 > 12 * 12)
        return rgb(30 + d, 92 + d, 36 + d); /* a darker rim */
    if (cy == 0 || (cx > 0 && (cy == cx / 2 || cy == -cx / 2)) || (cx < 0 && (cy == -cx / 2 || cy == cx / 2)))
        return rgb(98 + d, 168 + d, 84 + d); /* veins */
    return rgb(46 + d, 130 + d, 48 + d);
}

/* A vine: ragged strands of leaves hanging down the whole tile, thicker
 * near the top, a few leaves on each. */
static uint32_t vine(int x, int y)
{
    uint32_t h = hash3((uint32_t)(x / 2), 0, 650);
    int len = 8 + (int)(h % 9u); /* how far this strand hangs */
    int d = shade(x, y, 651, 12);

    if (y > len && hash3((uint32_t)x, (uint32_t)y, 652) % 6u != 0)
        return CLEAR;
    if (y > len + 2 || hash3((uint32_t)x, (uint32_t)y, 653) % 7u == 0)
        return CLEAR;
    if (y < 2 || x % 3 == 0)
        return rgb(34 + d, 92 + d, 30 + d / 2); /* the stem, dark */
    return rgb(58 + d, 128 + d, 44 + d / 2);
}

uint32_t blocktex_more3_texel(int tile, int x, int y)
{
    switch (tile) {
    case TILE_TULIP: return tulip(x, y);
    case TILE_ALLIUM: return allium(x, y);
    case TILE_CORNFLOWER: return cornflower(x, y);
    case TILE_SUNFLOWER: return sunflower(x, y);
    case TILE_TALL_GRASS: return tall_grass(x, y);
    case TILE_LARGE_FERN: return large_fern(x, y);
    case TILE_LILY_PAD: return lily_pad(x, y);
    case TILE_VINE: return vine(x, y);
    default: return rgb(255, 0, 255);
    }
}
