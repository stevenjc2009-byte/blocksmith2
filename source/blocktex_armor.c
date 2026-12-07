#include "blocktex_internal.h"

/* PLAY-1: the twelve armor items' pictures (TILE_ARMOR_FIRST ..), my own
 * pixel art, drawn in code. Each piece is the left half of its picture,
 * eight texels across, mirrored for the right with the lit edge (h) turned
 * to the shade (s). o outline, b the metal or leather, h lit, s shade; a
 * point is clear where it is a dot. */

#define CLEAR 0x00000000u

static const char k_half[4][16][9] = {
    { /* helmet */
        "........", "........", "....oooo", "...ohhhb", "..ohhbbb", "..ohbbbb", "..obbbbb",
        "..obbbbb", "..obbbbb", "..obbooo", "..obbo..", "..obbo..", "..oooo..", "........",
        "........", "........" },
    { /* chestplate */
        "........", ".oooo...", ".ohhboo.", "ohhbbbbb", "ohbbbbbb", "obbbbbbb", "obbbbbbb",
        "oobbbbbb", ".obbbbbb", ".obbbbbb", ".obbbbbb", ".obbbbbb", ".ooooooo", "........",
        "........", "........" },
    { /* leggings */
        "........", "..oooooo", "..ohhbbb", "..obbbbb", "..obbbbb", "..obbbbb", "..obbbbb",
        "..obbbo.", "..obbbo.", "..obbbo.", "..obbbo.", "..obbbo.", "..ooooo.", "........",
        "........", "........" },
    { /* boots */
        "........", "........", "........", "........", "........", "..oooo..", "..oooo..",
        "..ohbo..", "..ohbo..", "..obbo..", "..obbbbo", "..obbbbo", "..oooooo", "........",
        "........", "........" },
};

/* [kind][o, b, h, s] as r, g, b. */
static const int k_pal[3][4][3] = {
    { { 60, 36, 20 }, { 150, 98, 56 }, { 184, 128, 78 }, { 112, 70, 38 } },      /* leather */
    { { 50, 52, 58 }, { 196, 198, 204 }, { 236, 238, 242 }, { 140, 142, 150 } }, /* iron */
    { { 24, 70, 74 }, { 82, 214, 206 }, { 170, 246, 240 }, { 46, 150, 150 } },   /* diamond */
};

uint32_t blocktex_armor_texel(int tile, int x, int y)
{
    int t = tile - TILE_ARMOR_FIRST, kind = t / 4, place = t % 4, pal;
    char c;

    if (t < 0 || t >= 12 || x < 0 || x > 15 || y < 0 || y > 15)
        return CLEAR;
    c = x < 8 ? k_half[place][y][x] : k_half[place][y][15 - x];
    if (x >= 8 && c == 'h')
        c = 's';
    switch (c) {
    case 'o': pal = 0; break;
    case 'b': pal = 1; break;
    case 'h': pal = 2; break;
    case 's': pal = 3; break;
    default: return CLEAR;
    }
    return rgb(k_pal[kind][pal][0], k_pal[kind][pal][1], k_pal[kind][pal][2]);
}
