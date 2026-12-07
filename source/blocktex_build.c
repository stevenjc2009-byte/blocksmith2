#include <stdlib.h>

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

/* BUILD-6: iron, light at its top-left edge. */
static uint32_t iron(int x, int y)
{
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 235), 10);

    return x == 0 || y == 0 ? rgb(170 + d, 170 + d, 176 + d) : rgb(96 + d, 96 + d, 102 + d);
}

/* A hopper's top: an iron rim round a dark funnel, darker to its middle. */
static uint32_t hopper_top(int x, int y)
{
    int r = abs(2 * x - (T - 1)) > abs(2 * y - (T - 1)) ? abs(2 * x - (T - 1)) : abs(2 * y - (T - 1));

    if (r >= T - 4)
        return iron(x, y);
    return r >= 6 ? rgb(46, 46, 50) : rgb(24, 24, 26);
}

/* Its side: iron, its bottom narrowing to the spout, the rest see-through
 * dark. */
static uint32_t hopper_side(int x, int y)
{
    int in = y < 10 ? 0 : y < 13 ? 3 : 6;

    if (x < in || x > T - 1 - in)
        return rgb(30, 30, 32);
    return y == 9 || y == 12 ? rgb(60, 60, 64) : iron(x, y);
}

/* A dropper's front: cobble round a dark mouth. */
static uint32_t dropper_front(int x, int y)
{
    if (x >= 5 && x <= 10 && y >= 5 && y <= 10)
        return x == 5 || y == 5 ? rgb(70, 70, 72) : rgb(22, 22, 24);
    return blocktex_cobble_texel(x, y);
}

/* A note block's side: planks in a dark rim, a grille of dark holes. */
static uint32_t note_side(int x, int y)
{
    if (x >= 3 && x <= 12 && y >= 3 && y <= 12 && x % 3 == 0 && y % 3 == 0)
        return rgb(40, 26, 16);
    return edge(x, y, blocktex_planks_texel(x, y), rgb(76, 50, 30));
}

/* BUILD-4: a banner's cloth, near white so its dye's tint shows true: a
 * pale border, two pale stripes and a diamond across the middle. */
static uint32_t banner(int x, int y)
{
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 237), 8), g = 236 + d;

    if (x <= 1 || x >= T - 2 || y >= T - 2)
        g = 196 + d;
    else if (y == 3 || y == 12 || abs(x - 7) + abs(y - 7) == 3)
        g = 206 + d;
    return rgb(g, g, g);
}

/* An item frame: a wooden rim round leather. */
static uint32_t frame(int x, int y)
{
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 239), 14);

    if (x <= 1 || y <= 1 || x >= T - 2 || y >= T - 2)
        return x == 0 || y == 0 ? rgb(170 + d, 128 + d, 76) : rgb(120 + d, 86 + d, 48);
    return rgb(150 + d, 96 + d, 58 + d / 2);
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
    case TILE_HOPPER_TOP:
        return hopper_top(x, y);
    case TILE_HOPPER_SIDE:
        return hopper_side(x, y);
    case TILE_DROPPER_FRONT:
        return dropper_front(x, y);
    case TILE_NOTE_SIDE:
        return note_side(x, y);
    case TILE_BANNER:
        return banner(x, y);
    case TILE_ITEM_FRAME:
        return frame(x, y);
    default:
        return arm(x, y);
    }
}
