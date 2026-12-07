#include "blocktex_internal.h"

/* The build picks' tiles (build_tiles.h), my own pixel art drawn in code.
 * Texel row 0 is a tile's top; a piston's side is drawn with its front
 * at the top (piston_spin_uv() turns it the way the front looks). */

#define T BLOCKTEX_TILE

static uint32_t edge(int x, int y, uint32_t c, uint32_t rim)
{
    return x == 0 || y == 0 || x == T - 1 || y == T - 1 ? rim : c;
}

/* A piston's side: cobble below, a band of planks (its head) over the top
 * four rows, an iron strip down the middle of the stone. */
static uint32_t side(int x, int y)
{
    if (y < 4)
        return y == 3 ? rgb(70, 52, 30) : blocktex_planks_texel(x, y);
    if (x >= 6 && x <= 9 && y >= 5 && y <= 12)
        return x == 6 || y == 5 ? rgb(196, 196, 200) : rgb(150, 150, 156);
    return blocktex_cobble_texel(x, y);
}

/* Its back: cobble with an iron plate in the middle. */
static uint32_t back(int x, int y)
{
    if (x >= 4 && x <= 11 && y >= 4 && y <= 11)
        return x == 4 || y == 4 ? rgb(200, 200, 204) : rgb(140, 140, 146);
    return blocktex_cobble_texel(x, y);
}

/* The head's face: planks in a dark rim; the sticky one's with a green
 * middle. */
static uint32_t front(int x, int y, int sticky)
{
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 231), 16);

    if (sticky && x >= 3 && x <= 12 && y >= 3 && y <= 12)
        return rgb(84 + d, 170 + d, 70 + d / 2);
    return edge(x, y, blocktex_planks_texel(x, y), rgb(80, 60, 36));
}

/* A pushed-out piston's front: cobble round a dark hole, the arm's end in
 * the middle. */
static uint32_t inner(int x, int y)
{
    if (x >= 6 && x <= 9 && y >= 6 && y <= 9)
        return rgb(150, 128, 92);
    if (x >= 2 && x <= 13 && y >= 2 && y <= 13)
        return rgb(30, 28, 26);
    return blocktex_cobble_texel(x, y);
}

/* The arm: oak running the length of the tile, lit at its top. */
static uint32_t arm(int x, int y)
{
    int d = wobble(hash3((uint32_t)(x / 2), (uint32_t)y, 233), 12);

    if (x % 4 == 0)
        return rgb(120 + d, 92 + d, 54);
    return rgb(170 + d, 136 + d, 86 + d / 2);
}

uint32_t blocktex_build_texel(int tile, int x, int y)
{
    switch (tile) {
    case TILE_PISTON_SIDE:
        return side(x, y);
    case TILE_PISTON_BACK:
        return back(x, y);
    case TILE_PISTON_FRONT:
        return front(x, y, 0);
    case TILE_STICKY_FRONT:
        return front(x, y, 1);
    case TILE_PISTON_INNER:
        return inner(x, y);
    default:
        return arm(x, y);
    }
}
