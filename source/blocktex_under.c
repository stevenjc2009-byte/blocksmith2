#include "blocktex_internal.h"

/* und- group: the underworld's tiles (TILE_RIFT .. TILE_EMBERGLOW, spare
 * tiles), drawn in code, my own pixel art. Every texel is solid. */

/* The rift: violet and magenta swirls round a bright core, rings by the
 * distance from the middle bent by a hash wobble. */
static uint32_t rift(int x, int y)
{
    int dx = 2 * x - 15, dy = 2 * y - 15, d = dx * dx + dy * dy;
    int ring = (d / 24 + (int)(hash3((uint32_t)x, (uint32_t)y, 91u) % 3u)) % 4;

    if (d < 20)
        return rgb(255, 210, 250);
    switch (ring) {
    case 0: return rgb(230, 90, 220);
    case 1: return rgb(150, 40, 190);
    case 2: return rgb(200, 70, 160);
    default: return rgb(100, 20, 140);
    }
}

/* Cinder rock: dark red-brown, rough, with black pits and a few glowing
 * orange cracks along a jagged line. */
static uint32_t cinder(int x, int y)
{
    uint32_t h = hash3((uint32_t)x, (uint32_t)y, 17u);
    int v = wobble(h, 14), crack = (x * 3 + y * 5 + (int)(hash3((uint32_t)(x / 4), 0u, 5u) % 4u)) % 13;

    if (h % 11u == 0u)
        return rgb(34, 14, 14);
    if (crack == 0 && y % 5 != 2)
        return rgb(220, 96, 30);
    return rgb(96 + v, 34 + v / 2, 30 + v / 2);
}

/* Ash sand: soft grey with a warm tint, fine speckles light and dark. */
static uint32_t ash(int x, int y)
{
    uint32_t h = hash3((uint32_t)x, (uint32_t)y, 29u);
    int v = wobble(h, 10);

    if (h % 9u == 0u)
        return rgb(70, 62, 60);
    if (h % 13u == 1u)
        return rgb(160, 150, 140);
    return rgb(112 + v, 102 + v, 96 + v);
}

/* Emberglow: bright orange-yellow knots on dark rock, a pale core in each. */
static uint32_t ember(int x, int y)
{
    static const signed char k_knots[4][2] = { { 4, 4 }, { 11, 3 }, { 7, 10 }, { 13, 12 } };
    int k, best = 99;

    for (k = 0; k < 4; k++) {
        int dx = x - k_knots[k][0], dy = y - k_knots[k][1], d = dx * dx + dy * dy;

        if (d < best)
            best = d;
    }
    if (best <= 1)
        return rgb(255, 240, 170);
    if (best <= 5)
        return rgb(250, 180, 60);
    if (best <= 9)
        return rgb(200, 100, 30);
    return rgb(70 + wobble(hash3((uint32_t)x, (uint32_t)y, 43u), 8), 26, 22);
}

uint32_t blocktex_under_texel(int tile, int x, int y)
{
    switch (tile) {
    case TILE_RIFT: return rift(x, y);
    case TILE_CINDERROCK: return cinder(x, y);
    case TILE_ASHSAND: return ash(x, y);
    case TILE_EMBERGLOW: return ember(x, y);
    default: return 0x00000000u;
    }
}
