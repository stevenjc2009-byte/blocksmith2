#include <stdbool.h>
#include <stdlib.h>

#include "blocktex_internal.h"

/* PLAY-8: the brewing stand's faces and the potions' icons
 * (TILE_BREW_FIRST ..), my own pixel art worked out texel by texel: a
 * stand of dark wood on a stone foot with a brass rod up its middle and two
 * small flasks hung on it; a round flask with a cork, its glass lit on the
 * left, filled with the potion's colour. */

#define CLEAR 0x00000000u

/* A little roughness so a face is not flat: -3 .. +3. */
static int grain(int tile, int x, int y)
{
    unsigned n = ((unsigned)x * 73u ^ (unsigned)y * 151u ^ (unsigned)tile * 29u) * 2654435761u >> 28;

    return (int)(n % 7u) - 3;
}

static uint32_t stone(int tile, int x, int y)
{
    int v = 118 + 3 * grain(tile, x, y) - (x == 0 || y == 0 || x == 15 || y == 15 ? 20 : 0);

    return rgb(v, v, v + 4);
}

/* Inside the flask's outline: the body a disc, the neck, the cork. */
static int flask_in(int x, int y)
{
    int dx = 2 * x - 15, dy = 2 * y - 20;

    return dx * dx + dy * dy <= 10 * 10 || (x >= 6 && x <= 9 && y >= 1 && y <= 6);
}

static uint32_t potion(int tile, int x, int y)
{
    static const unsigned char k_liquid[3][3] = { { 214, 40, 52 }, { 96, 196, 236 }, { 58, 52, 170 } };
    const unsigned char *c = k_liquid[tile - TILE_POTION_HEAL];

    if (!flask_in(x, y))
        return (flask_in(x - 1, y) || flask_in(x + 1, y) || flask_in(x, y - 1) || flask_in(x, y + 1)) ? rgb(34, 30, 40)
                                                                                                    : CLEAR;
    if (y <= 2)
        return rgb(150, 104, 60); /* the cork */
    if (y < 8)
        return x == 6 ? rgb(236, 240, 248) : rgb(190, 206, 222); /* the glass of the neck */
    if (x <= 4 && y <= 11)
        return rgb((c[0] + 255) / 2, (c[1] + 255) / 2, (c[2] + 255) / 2); /* the glass catching the light */
    return y > 12 ? rgb(c[0] - 30, c[1] * 3 / 4, c[2] * 3 / 4) : rgb(c[0], c[1], c[2]); /* darker at the bottom */
}

/* The stand from the side: wood, the rod, two flasks, the stone foot. */
static uint32_t side(int tile, int x, int y)
{
    int v = grain(tile, x, y);

    if (y >= 13)
        return stone(tile, x, y);
    if (x == 7 || x == 8)
        return rgb(206 + 3 * v, 168 + 3 * v, 64); /* the brass rod */
    if (y >= 7 && y <= 11 && ((x >= 2 && x <= 5) || (x >= 10 && x <= 13)))
        return x < 7 ? rgb(196, 52, 60) : rgb(70, 62, 182); /* a red flask, a blue one */
    if (y == 6 && (x == 3 || x == 4 || x == 11 || x == 12))
        return rgb(200, 210, 224); /* their necks */
    return rgb(84 + 2 * v, 58 + 2 * v, 40 + v); /* dark wood */
}

/* From above: the stone foot, the rod's end in the middle, three flask tops. */
static uint32_t top(int tile, int x, int y)
{
    int dx = 2 * x - 15, dy = 2 * y - 15;

    if (dx * dx + dy * dy <= 3 * 3)
        return rgb(226, 186, 76); /* the rod's end */
    if ((x >= 2 && x <= 4 && y >= 2 && y <= 4) || (x >= 11 && x <= 13 && y >= 2 && y <= 4) ||
        (x >= 6 && x <= 9 && y >= 11 && y <= 13))
        return rgb(150, 104, 60); /* the corks */
    return stone(tile, x, y);
}

/* PLAY-10: the dark heart, a shape of two round tops and a point, in
 * doubled steps from the tile's middle. */
static bool heart_in(int x, int y)
{
    int dx = 2 * x - 15, dy = 2 * y;

    return (dx + 5) * (dx + 5) + (dy - 10) * (dy - 10) <= 7 * 7 ||
           (dx - 5) * (dx - 5) + (dy - 10) * (dy - 10) <= 7 * 7 ||
           (dy >= 10 && dy <= 28 && abs(dx) * 17 <= (28 - dy) * 12);
}

static uint32_t heart(int x, int y)
{
    int dx = 2 * x - 15, dy = 2 * y;

    if (!heart_in(x, y))
        return (heart_in(x - 1, y) || heart_in(x + 1, y) || heart_in(x, y - 1) || heart_in(x, y + 1))
                   ? rgb(26, 8, 18) : CLEAR; /* a dark edge round it */
    if ((dx + 6) * (dx + 6) + (dy - 8) * (dy - 8) <= 3 * 3)
        return rgb(236, 120, 136); /* where the light catches it */
    return dy > 20 ? rgb(84, 10, 30) : rgb(138, 18, 46);
}

/* LIGHT-17: the floating specks' tile: pale dust in the top half, the
 * underworld's embers below (specks.c takes 4 x 4 pieces). */
static uint32_t speck(int tile, int x, int y)
{
    int v = grain(tile, x, y);

    if (y < 8)
        return rgb(214 + 4 * v, 206 + 4 * v, 184 + 4 * v);
    return rgb(255, 150 + 12 * v, 52 + 6 * v);
}

uint32_t blocktex_brew_texel(int tile, int x, int y)
{
    if (tile < TILE_BREW_FIRST || tile >= TILE_BREW_END || x < 0 || x > 15 || y < 0 || y > 15)
        return CLEAR;
    switch (tile) {
    case TILE_BREW_TOP:    return top(tile, x, y);
    case TILE_BREW_SIDE:   return side(tile, x, y);
    case TILE_BREW_BOTTOM: return stone(tile, x, y);
    case TILE_DARK_HEART:  return heart(x, y);
    case TILE_SPECK:       return speck(tile, x, y);
    default:               return potion(tile, x, y);
    }
}
