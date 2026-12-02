#include "blocktex_internal.h"

/* mel- group: the four stages of a pumpkin or melon stem (crossed quads,
 * so every texel solid or clear), the two seed packets and the melon
 * slice: the spare tiles TILE_STEM_0 .. TILE_MELON_SLICE, drawn in code,
 * my own pixel art. */

#define CLEAR 0x00000000u

/* Stem stage `stage`: a stalk two texels wide from the ground up, 4, 7, 10
 * then 13 high, a leaf to each side from the second stage, the full grown
 * stem's top gone brown and bent. */
static uint32_t stem_texel(int stage, int x, int y)
{
    int up = 15 - y, h = 4 + 3 * stage, d = wobble(hash3((uint32_t)x, (uint32_t)y, (uint32_t)stage + 40u), 8);
    int bend = stage == 3 && up >= h - 3 ? 1 : 0;
    int lx = x - bend;

    if (up < h && (lx == 7 || lx == 8)) {
        if (stage == 3 && up >= h - 4)
            return rgb(150 + d, 118 + d, 52); /* ripe: brown */
        return rgb(70 + d, 148 + d, 44 + d / 2);
    }
    if (stage >= 1 && up == h / 2 && (x == 5 || x == 6 || x == 9 || x == 10))
        return rgb(58 + d, 128 + d, 38);
    if (stage >= 2 && up == h / 2 + 1 && (x == 4 || x == 11))
        return rgb(52 + d, 118 + d, 34);
    return CLEAR;
}

/* o outline, c seed, C its lit edge. */
static const char k_seeds[16][17] = {
    "................",
    "................",
    "....oo......oo..",
    "...oCco....oCco.",
    "...oCco....oCco.",
    "....oo......oo..",
    "................",
    "......oo........",
    ".....oCco.......",
    ".....oCco....oo.",
    "......oo....oCco",
    "............oCco",
    "..oo.........oo.",
    ".oCco...........",
    ".oCco...........",
    "..oo............",
};

static uint32_t seed_texel(bool melon, int x, int y)
{
    switch (k_seeds[y][x]) {
    case 'o': return melon ? rgb(24, 24, 20) : rgb(120, 104, 56);
    case 'c': return melon ? rgb(52, 46, 40) : rgb(226, 214, 150);
    case 'C': return melon ? rgb(84, 76, 66) : rgb(244, 236, 190);
    default: return CLEAR;
    }
}

/* G rind, g its pale inside edge, r flesh, s a seed. A wedge: round side down. */
static const char k_slice[16][17] = {
    "................",
    "................",
    "................",
    "................",
    "....ggggggggg...",
    "...gGrrrrrrrrg..",
    "...GrrsrrrrsrG..",
    "....GrrrrrrrrG..",
    "....GrrrsrrrrG..",
    ".....GrrrrrrG...",
    ".....GrrrrrrG...",
    "......GrrrrG....",
    ".......GrrG.....",
    "........GG......",
    "................",
    "................",
};

static uint32_t slice_texel(int x, int y)
{
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 47u), 6);

    switch (k_slice[y][x]) {
    case 'G': return rgb(46 + d, 118 + d, 44);
    case 'g': return rgb(206, 232, 168);
    case 'r': return rgb(220 + d, 52 + d, 66 + d);
    case 's': return rgb(34, 30, 28);
    default: return CLEAR;
    }
}

uint32_t blocktex_melon_texel(int tile, int x, int y)
{
    if (tile >= TILE_STEM_0 && tile < TILE_STEM_0 + 4)
        return stem_texel(tile - TILE_STEM_0, x, y);
    if (tile == TILE_PUMPKIN_SEEDS || tile == TILE_MELON_SEEDS)
        return seed_texel(tile == TILE_MELON_SEEDS, x, y);
    return slice_texel(x, y);
}
