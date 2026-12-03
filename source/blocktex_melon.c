#include "blocktex_internal.h"

/* mel- group: the four stages of a pumpkin or melon stem (crossed quads,
 * so every texel solid or clear), the two seed packets, the melon slice
 * (the spare tiles TILE_STEM_0 .. TILE_MELON_SLICE) and the tops of a
 * pumpkin and a melon (bugs-8, whole squares), drawn in code, my own
 * pixel art. */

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

/* A pumpkin seen from above: ribs running out from the middle, the
 * stem's brown stub in the centre. */
static uint32_t pumpkin_top_texel(int x, int y)
{
    int dx = x < 8 ? 7 - x : x - 8, dy = y < 8 ? 7 - y : y - 8;
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 53u), 10);
    int rib = ((x < 8 ? 7 - x : x - 8) * 3 + (y < 8 ? 7 - y : y - 8) * 3) % 4; /* diamond bands */

    if (dx <= 1 && dy <= 1)
        return (dx == 1 && dy == 1) ? rgb(70 + d, 84 + d, 34) : rgb(120 + d, 104 + d, 48); /* the stub */
    if (dx >= 7 || dy >= 7)
        return rgb(150 + d, 74 + d, 14); /* the rim, darker */
    return rib == 0 ? rgb(186 + d, 96 + d, 18) : rgb(224 + d, 128 + d, 30 + d / 2);
}

/* A melon seen from above: dark and light green stripes, the stem's scar
 * in the middle. */
static uint32_t melon_top_texel(int x, int y)
{
    int dx = x < 8 ? 7 - x : x - 8, dy = y < 8 ? 7 - y : y - 8;
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 59u), 8);
    int band = (x + wobble(hash3((uint32_t)x, 0u, 61u), 2)) % 4;

    if (dx <= 1 && dy <= 1)
        return rgb(112 + d, 98 + d, 52); /* the scar */
    if (dx >= 7 || dy >= 7)
        return rgb(40 + d, 100 + d, 36);
    return band < 2 ? rgb(60 + d, 138 + d, 48) : rgb(104 + d, 176 + d, 76);
}

uint32_t blocktex_melon_texel(int tile, int x, int y)
{
    if (tile == TILE_PUMPKIN_TOP)
        return pumpkin_top_texel(x, y);
    if (tile == TILE_MELON_TOP)
        return melon_top_texel(x, y);
    if (tile >= TILE_STEM_0 && tile < TILE_STEM_0 + 4)
        return stem_texel(tile - TILE_STEM_0, x, y);
    if (tile == TILE_PUMPKIN_SEEDS || tile == TILE_MELON_SEEDS)
        return seed_texel(tile == TILE_MELON_SEEDS, x, y);
    return slice_texel(x, y);
}
