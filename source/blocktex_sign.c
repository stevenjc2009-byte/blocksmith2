#include "blocktex_internal.h"
#include "blocktex_tag.h"
#include "font.h"

/* Row 7-10's sign tiles (blocktex.h), drawn in code like the rest: the
 * board on a sign's front, and the font's letters for the words on it. */

#define CLEAR 0x00000000u /* a cut-out texel: alpha 0 */
#define INK 0xFFFFFFFFu   /* a letter's texel: white, solid (row 9-16; signs draw it black) */
#define TAG_CELL 39       /* row 9-16: the name tag's box, the last cell */
#define CELL 8            /* a letter's cell, four to a tile */

_Static_assert(TILE_GLYPHS_END - TILE_GLYPHS + 1 == (FONT_GLYPHS + 3) / 4, "a cell for every letter");
_Static_assert(TAG_CELL >= FONT_GLYPHS && TAG_CELL < (TILE_GLYPHS_END - TILE_GLYPHS + 1) * 4, "the tag's own cell");

/* The board: pale oak boards running across, darker where two meet (rows
 * 5 and 10), in a dark frame one texel wide, so the words stand out. */
static uint32_t board(int x, int y)
{
    int d = wobble(hash3((uint32_t)x / 4, (uint32_t)y, 770), 6);

    if (x == 0 || y == 0 || x == 15 || y == 15)
        return rgb(112 + d, 80 + d, 44 + d / 2);
    if (y == 5 || y == 10)
        d -= 16;
    return rgb(204 + d, 166 + d, 106 + d * 6 / 10);
}

/* Letter g's cell: the tile it is in, and its top left there. */
static void cell_of(int g, int *tile, int *x0, int *y0)
{
    *tile = TILE_GLYPHS + g / 4;
    *x0 = (g % 2) * CELL;
    *y0 = (g / 2 % 2) * CELL;
}

/* A letter's texel: ink where the font has a pixel, clear elsewhere. */
static uint32_t glyph(int tile, int x, int y)
{
    int g = (tile - TILE_GLYPHS) * 4 + (y / CELL) * 2 + x / CELL;
    const unsigned char *row = font_glyph_rows(g);
    int cx = x % CELL, cy = y % CELL;

    if (g == TAG_CELL)
        return 0xFFFFFF00u | BLOCKTEX_TAG_ALPHA;
    if (row == 0 || cx >= FONT_W || cy >= FONT_H)
        return CLEAR;
    return (row[cy] & (0x10 >> cx)) ? INK : CLEAR;
}

uint32_t blocktex_sign_texel(int tile, int x, int y)
{
    return tile == TILE_SIGN ? board(x, y) : glyph(tile, x, y);
}

void blocktex_glyph_uv(int g, float uv[4])
{
    int tile, x0, y0;

    if (g < 0 || g >= FONT_GLYPHS)
        g = 0;
    cell_of(g, &tile, &x0, &y0);
    blocktex_sub_uv(tile, x0, y0, x0 + FONT_W, y0 + FONT_H, uv);
}

void blocktex_tag_uv(float uv[4])
{
    int tile, x0, y0;

    cell_of(TAG_CELL, &tile, &x0, &y0);
    blocktex_sub_uv(tile, x0 + 1, y0 + 1, x0 + CELL - 1, y0 + CELL - 1, uv);
}
