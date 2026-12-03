#include "blocktex_internal.h"

/* The v0.4.0 blocks' tiles (TILE_MORE_FIRST on, spare tiles), drawn in
 * code, my own pixel art: soft and wrapping, so a wall of them does not
 * show the tile (blocktex_looks.c). */

static int grain(int x, int y, uint32_t seed, int amount)
{
    return wobble(hash3((uint32_t)x, (uint32_t)y, seed), amount);
}

/* Polished stone: even grey with long soft streaks, a faint light edge
 * along the top and left and a faint dark one along the other two. */
static uint32_t polished(int x, int y)
{
    int v = 142 + grain(x, y, 300, 3) + blocktex_vnoise(x, y, 8, 5, 301);

    if (x == 15 || y == 15)
        v -= 11;
    else if (x == 0 || y == 0)
        v += 7;
    return rgb(v, v, v + 3);
}

/* A cave rock: a soft ground of two scales with grains of a lighter and a
 * darker mineral scattered through it, some two texels long. */
static uint32_t rock(int x, int y, const int base[3], const int lit[3], const int dim[3], uint32_t seed)
{
    uint32_t h = hash3((uint32_t)x, (uint32_t)y, seed), l = hash3((uint32_t)((x + 15) & 15), (uint32_t)y, seed);
    int d = wobble(h >> 8, 7) + blocktex_vnoise(x, y, 4, 7, seed + 1) + blocktex_vnoise(x, y, 8, 3, seed + 2);
    const int *c = h % 9u == 0 || l % 9u == 0 ? lit : h % 7u == 1 ? dim : base;

    return rgb(c[0] + d, c[1] + d, c[2] + d);
}

uint32_t blocktex_more_texel(int tile, int x, int y)
{
    static const int k_red[3][3] = { { 150, 104, 88 }, { 190, 140, 120 }, { 112, 74, 64 } };
    static const int k_pale[3][3] = { { 188, 188, 184 }, { 218, 218, 214 }, { 140, 140, 142 } };
    static const int k_dark[3][3] = { { 88, 90, 96 }, { 118, 121, 128 }, { 62, 64, 70 } };

    switch (tile) {
    case TILE_POLISHED_STONE: return polished(x, y);
    case TILE_RED_ROCK: return rock(x, y, k_red[0], k_red[1], k_red[2], 310);
    case TILE_PALE_ROCK: return rock(x, y, k_pale[0], k_pale[1], k_pale[2], 320);
    case TILE_DARK_ROCK: return rock(x, y, k_dark[0], k_dark[1], k_dark[2], 330);
    default: return rgb(255, 0, 255);
    }
}
