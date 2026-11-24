#include "blocktex_internal.h"

/* The tiles of row 5-09's special blocks (kickoff P-5), drawn in code like
 * the rest: the crafting table so far. Kept apart from blocktex.c only for
 * its length. Every texel is solid (alpha 0xFF): these are whole cubes. */

/* Dark wood for the table's frame and its legs. */
static uint32_t frame(int x, int y, int seed)
{
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, (uint32_t)seed), 5);

    return rgb(96 + d, 66 + d, 36 + d / 2);
}

/* Steel for the tools hung on the sides: lighter on the top rows. */
static uint32_t steel(int x, int y, int top)
{
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 71), 6);
    int lit = y == top ? 30 : 0;

    return rgb(150 + d + lit, 152 + d + lit, 160 + d + lit);
}

/* The top: a light board framed in dark wood, scored into a 3 by 3 grid
 * (lines at texels 5 and 10) for the nine squares of the crafting grid. */
static uint32_t table_top(int x, int y)
{
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 61), 6);

    if (x == 0 || y == 0 || x == 15 || y == 15)
        return frame(x, y, 62);
    if (x == 5 || x == 10 || y == 5 || y == 10)
        return rgb(118 + d, 84 + d, 48 + d / 2); /* the scored lines */
    return rgb(190 + d, 152 + d, 98 + d * 6 / 10);
}

/* What every side shares: planks, under the top's dark edge (rows 0 to 2)
 * and between two dark legs (columns 0, 1, 14 and 15). Returns 0 where the
 * side's own picture may go. */
static uint32_t table_body(int x, int y)
{
    if (y <= 2)
        return y == 2 ? rgb(70, 46, 24) : frame(x, y, 63); /* the top's edge, its shadow */
    if (x <= 1 || x >= 14)
        return frame(x, y, 64);
    return 0;
}

/* One side: a hammer hung on it, its handle down the middle (columns 7
 * and 8, rows 7 to 13) under a steel head (columns 4 to 11, rows 4 to 6). */
static uint32_t table_side(int x, int y)
{
    uint32_t c = table_body(x, y);

    if (c != 0)
        return c;
    if (y >= 4 && y <= 6 && x >= 4 && x <= 11)
        return steel(x, y, 4);
    if (y >= 7 && y <= 13 && (x == 7 || x == 8))
        return x == 7 ? rgb(150, 112, 60) : rgb(110, 80, 40); /* the handle, lit on the left */
    return blocktex_planks_texel(x, y);
}

/* The other side (the front): a saw, its blade (columns 3 to 11, rows 7 to
 * 10) toothed along the bottom row, its handle at the right end. */
static uint32_t table_front(int x, int y)
{
    uint32_t c = table_body(x, y);

    if (c != 0)
        return c;
    if (x >= 3 && x <= 11 && y >= 7 && y <= 9)
        return steel(x, y, 7);
    if (x >= 3 && x <= 11 && y == 10 && x % 2 == 1)
        return steel(x, y, 7); /* the teeth */
    if (x >= 12 && x <= 13 && y >= 6 && y <= 10)
        return (x + y) % 3 == 0 ? rgb(96, 50, 30) : rgb(132, 70, 40); /* the handle */
    return blocktex_planks_texel(x, y);
}

uint32_t blocktex_box_texel(int tile, int x, int y)
{
    switch (tile) {
    case TILE_TABLE_TOP:   return table_top(x, y);
    case TILE_TABLE_SIDE:  return table_side(x, y);
    case TILE_TABLE_FRONT: return table_front(x, y);
    default:               return rgb(255, 0, 255);
    }
}
