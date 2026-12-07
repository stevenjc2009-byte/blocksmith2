#include "blocktex_internal.h"

/* ITM-1: the shears' icon (TILE_KIT_FIRST ..), my own pixel art drawn in
 * code: two iron blades crossed at a pivot, two red loops for the fingers.
 * A letter is a colour, a dot is clear (cut out). PLAY-9: the anvil's top
 * and side, solid dark iron worked out texel by texel. */

#define CLEAR 0x00000000u

#define ART 1 /* the tiles drawn as letters: the shears */

static const char *const k_art[ART][16] = {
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

/* PLAY-9: an anvil's iron at (x, y): a worn face, lighter where it is
 * struck (the top's middle), a dark rim; the side its outline, a block
 * over a waist over a foot, the rest in shadow. Solid everywhere. */
static uint32_t anvil(bool top, int x, int y)
{
    unsigned n = ((unsigned)x * 73u ^ (unsigned)y * 151u ^ (top ? 0x55u : 0x2Au)) * 2654435761u >> 28;
    int v = 64 + (int)(n & 7u) * 3, rim = x == 0 || y == 0 || x == 15 || y == 15;

    if (top)
        v += x >= 3 && x <= 12 && y >= 4 && y <= 11 ? 30 : 0; /* the face it is struck on */
    else if (y >= 6 && y <= 10 && (x < 5 || x > 10))
        v -= 26; /* beside the waist: in shadow */
    else if (y >= 11 && (x < 2 || x > 13))
        v -= 18; /* past the foot */
    v -= rim ? 22 : 0;
    return rgb((unsigned char)v, (unsigned char)v, (unsigned char)(v + 6));
}

uint32_t blocktex_kit_texel(int tile, int x, int y)
{
    if (tile < TILE_KIT_FIRST || tile >= TILE_KIT_END || x < 0 || x > 15 || y < 0 || y > 15)
        return CLEAR;
    if (tile >= TILE_ANVIL_TOP)
        return anvil(tile == TILE_ANVIL_TOP, x, y);
    return colour(k_art[tile - TILE_KIT_FIRST][y][x]);
}

/* Every row of every icon is 16 wide. */
int blocktex_kit_rows_ok(void)
{
    int t, y, x, ok = 1;

    for (t = 0; t < ART; t++)
        for (y = 0; y < 16; y++) {
            for (x = 0; x < 16 && k_art[t][y][x] != 0; x++)
                ;
            ok &= x == 16 && k_art[t][y][16] == 0;
        }
    return ok;
}
