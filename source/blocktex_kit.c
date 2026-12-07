#include "blocktex_internal.h"

/* ITM-1: the shears' icon (TILE_KIT_FIRST ..), my own pixel art drawn in
 * code: two iron blades crossed at a pivot, two red loops for the fingers.
 * A letter is a colour, a dot is clear (cut out). */

#define CLEAR 0x00000000u

static const char *const k_art[TILE_KIT_END - TILE_KIT_FIRST][16] = {
    { /* the shears, blades up to the right */
        "................", "................", "...........iW...", "..........iW....", ".........iW..iW.",
        "........iW..iW..", ".......iW..iW...", "......iWWWiW....", ".....hpWWW......", "....hhh.hh......",
        "...h..hh..h.....", "...h..hh..h.....", "....hh..hh......", "................", "................",
        "................" },
};

/* The colours of a letter. */
static uint32_t colour(char c)
{
    switch (c) {
    case 'i': return rgb(112, 116, 124); /* a blade's dark edge */
    case 'W': return rgb(214, 218, 224); /* its bright iron */
    case 'p': return rgb(60, 60, 66);    /* the pivot */
    case 'h': return rgb(170, 44, 38);   /* the finger loops */
    default: return CLEAR;
    }
}

uint32_t blocktex_kit_texel(int tile, int x, int y)
{
    if (tile < TILE_KIT_FIRST || tile >= TILE_KIT_END || x < 0 || x > 15 || y < 0 || y > 15)
        return CLEAR;
    return colour(k_art[tile - TILE_KIT_FIRST][y][x]);
}

/* Every row of every icon is 16 wide. */
int blocktex_kit_rows_ok(void)
{
    int t, y, x, ok = 1;

    for (t = 0; t < TILE_KIT_END - TILE_KIT_FIRST; t++)
        for (y = 0; y < 16; y++) {
            for (x = 0; x < 16 && k_art[t][y][x] != 0; x++)
                ;
            ok &= x == 16 && k_art[t][y][16] == 0;
        }
    return ok;
}
