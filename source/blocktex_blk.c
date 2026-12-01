#include "blocktex_internal.h"

#include <stdlib.h>

/* The blk- group's tiles (blk.h), drawn in code like the others: the five
 * other woods' planks, the six saplings, and the decor blocks. Kept apart
 * from blocktex.c only for its length. */

#define CLEAR 0x00000000u /* a cut-out texel: alpha 0 */

static int ch(uint32_t c, int shift)
{
    return (int)((c >> shift) & 0xFF);
}

/* ---- planks ---------------------------------------------------------- */

/* The oak planks (blocktex_village.c), each channel scaled from oak's
 * plain wood (186, 150, 94) to another wood's (r, g, b): the same boards,
 * seams and grain in that wood's colour. */
static uint32_t planks(int x, int y, int r, int g, int b)
{
    uint32_t c = blocktex_planks_texel(x, y);

    return rgb(ch(c, 24) * r / 186, ch(c, 16) * g / 150, ch(c, 8) * b / 94);
}

/* ---- saplings -------------------------------------------------------- */

/* A sapling: a thin stem up from the bottom middle and a little crown of
 * leaves on it, cut out round them. shape 0 a round bush, 1 a cone of
 * needles, 2 a flat wide top; leaf and stem colours. */
static uint32_t sapling(int x, int y, int shape, const int leaf[3], const int stem[3])
{
    uint32_t h = hash3((uint32_t)x, (uint32_t)y, 201 + (uint32_t)shape);
    int d = wobble(h, 14), in;

    if ((x == 7 || x == 8) && y >= 10)
        return x == 7 || y > 12 ? rgb(stem[0] + d / 2, stem[1] + d / 2, stem[2] + d / 3) : CLEAR;
    if (shape == 1) /* a cone, wider each row down, from row 1 to row 11 */
        in = y >= 1 && y <= 11 && abs(2 * x - 15) <= y + (y % 3 == 0 ? -1 : 1);
    else if (shape == 2) /* flat: two wide rows of leaves on a fork */
        in = (y >= 4 && y <= 6 && x >= 2 && x <= 13 && (x + y) % 5 != 0) ||
             (y >= 7 && y <= 9 && (x == 6 || x == 9 || x == 7 || x == 8));
    else { /* round: a blob about 11 across, ragged at the edge */
        int dx = 2 * x - 15, dy = 2 * y - 12;

        in = dx * dx + dy * dy <= 100 + (int)(h % 40) - 20 && y <= 10;
    }
    if (!in)
        return CLEAR;
    if ((h >> 9) % 5 == 0)
        d -= 30; /* a shadowed leaf */
    return rgb(leaf[0] + d, leaf[1] + d, leaf[2] + d / 2);
}

static uint32_t sapling_tile(int i, int x, int y)
{
    static const int leaf[6][3] = {
        { 72, 140, 40 }, { 120, 168, 80 }, { 52, 100, 56 },
        { 46, 104, 30 }, { 56, 150, 30 },  { 120, 140, 44 },
    };
    static const int stem[6][3] = {
        { 104, 78, 44 }, { 210, 206, 196 }, { 78, 56, 34 },
        { 64, 44, 24 },  { 120, 92, 50 },   { 120, 104, 90 },
    };
    static const int shape[6] = { 0, 0, 1, 0, 0, 2 };

    return sapling(x, y, shape[i], leaf[i], stem[i]);
}

/* ---- wood and straw -------------------------------------------------- */

/* A bookshelf's side: oak boards along the top and bottom and a shelf
 * across the middle, each shelf a row of book spines in many colours. */
static uint32_t bookshelf(int x, int y)
{
    static const int k_spine[6][3] = {
        { 150, 40, 36 }, { 46, 70, 140 }, { 60, 110, 52 },
        { 140, 110, 50 }, { 100, 50, 110 }, { 70, 50, 36 },
    };
    int shelf = y < 8 ? 0 : 1, book = x / 2 + shelf * 9;
    uint32_t pick = hash3((uint32_t)book, 0, 211);
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 212), 8);
    const int *c = k_spine[pick % 6];

    if (y <= 1 || y == 14 || y == 15 || y == 7 || y == 8)
        return blocktex_planks_texel(x, y);
    if (pick % 7 == 0 && y < (shelf ? 11 : 4))
        return rgb(40, 28, 18); /* a gap above a short book */
    if (x % 2 == 1)
        d -= 18; /* the spine's edge */
    if (y == (shelf ? 11 : 4))
        return rgb(c[0] / 2 + 100, c[1] / 2 + 90, c[2] / 2 + 60); /* a band of gilt */
    return rgb(c[0] + d, c[1] + d, c[2] + d);
}

/* Hay: straw running up and down the sides, bound twice by darker bands;
 * on top the cut ends of the straw. */
static uint32_t hay(int x, int y, int top)
{
    uint32_t h = hash3((uint32_t)x, (uint32_t)(top ? y : y / 3), top ? 214 : 213);
    int d = wobble(h, 16);

    if (!top && (y == 3 || y == 4 || y == 11 || y == 12))
        return rgb(150 + d / 2, 108 + d / 2, 30 + d / 3); /* a binding */
    if (top && (h >> 10) % 5 == 0)
        d -= 34; /* the dark hollow of a straw */
    return rgb(214 + d, 176 + d, 50 + d / 2);
}

/* ---- pumpkins and melons --------------------------------------------- */

/* A pumpkin's orange side, ribbed up and down: darker every fourth column. */
static uint32_t pumpkin_side(int x, int y)
{
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 215), 8);

    if (x % 4 == 0)
        d -= 34;
    else if (x % 4 == 2)
        d += 10;
    if (y == 0 || y == 15)
        d -= 12;
    return rgb(222 + d, 128 + d, 24 + d / 3);
}

/* A carved face on a pumpkin's side: two triangle eyes and a jagged grin,
 * dark hollows, or with lit glowing (a jack o'lantern) the candle's
 * yellow light. */
static uint32_t pumpkin_face(int x, int y, int lit)
{
    int eye = y >= 4 && y <= 6 && ((x >= 3 && x <= 5) || (x >= 10 && x <= 12)) &&
              abs(2 * (x < 8 ? x - 4 : x - 11)) <= 2 * (y - 4);
    int grin = (y >= 10 && y <= 11 && x >= 3 && x <= 12) || (y == 9 && (x == 3 || x == 12)) ||
               (y == 12 && x >= 5 && x <= 10 && x % 3 != 1);

    if (!eye && !grin)
        return pumpkin_side(x, y);
    if (lit)
        return rgb(255, 214 - 6 * (y % 3), 90 - 10 * (x % 3));
    return rgb(56 - 2 * (y % 3), 28, 12);
}

/* A melon's side: stripes of dark and light green up and down. */
static uint32_t melon_side(int x, int y)
{
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 217), 10);

    if ((x + (y / 5)) % 4 == 0)
        return rgb(140 + d, 176 + d, 54 + d / 2);
    return rgb(84 + d, 130 + d, 30 + d / 2);
}

/* ---- stone ----------------------------------------------------------- */

/* Clay bricks, four texels high, half a brick out row on row, in pale mortar. */
static uint32_t bricks(int x, int y)
{
    int row = y / 4, joint = row % 2 ? 3 : 11;
    uint32_t brick = hash3((uint32_t)((x + 16 - joint) % 16 / 8), (uint32_t)row, 219);
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 220), 8) + (int)(brick % 15) - 7;

    if (y % 4 == 3 || x == joint)
        return rgb(176 + d / 2, 168 + d / 2, 156 + d / 2);
    if (y % 4 == 0)
        d += 10;
    return rgb(150 + d, 68 + d / 2, 52 + d / 2);
}

/* Stone bricks: two rows of blocks, the top one whole and the bottom one
 * two halves, dark gaps between, a lit top edge on each. kind 0 plain,
 * 1 mossy (green patches), 2 cracked (a dark crack across). */
static uint32_t stone_bricks(int x, int y, int kind)
{
    uint32_t h = hash3((uint32_t)x, (uint32_t)y, 221);
    int d = wobble(h, 8);

    if (y % 8 == 7 || (y < 8 ? x == 15 : x == 7))
        return rgb(70 + d / 2, 70 + d / 2, 72 + d / 2);
    if (y % 8 == 0)
        d += 14;
    else if (y % 8 == 6 || (y < 8 ? x == 14 : x == 6))
        d -= 14;
    if (kind == 1 && hash3((uint32_t)(x / 3), (uint32_t)(y / 2), 222) % 3 == 0)
        return rgb(84 + d, 118 + d, 60 + d / 2);
    if (kind == 2 && (abs(x - 3 - y / 2 - (y % 3 == 0)) == 0 || (y > 8 && abs(x - 9 - (y - 8) / 2) == 0)))
        return rgb(58 + d / 2, 58 + d / 2, 60 + d / 2);
    return rgb(126 + d, 126 + d, 128 + d);
}

/* Smooth stone: pale and even, a darker rim round the edge. */
static uint32_t smooth_stone(int x, int y)
{
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 223), 5);

    if (x == 0 || x == 15 || y == 0 || y == 15)
        d -= 26;
    return rgb(162 + d, 162 + d, 164 + d);
}

/* Cut sandstone: smooth, a band along the top and the bottom. Chiselled:
 * the bands, and a diamond cut in the middle. */
static uint32_t sandstone_cut(int x, int y, int chiselled)
{
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 224), 4);
    int r = abs(2 * x - 15) + abs(2 * y - 15);

    if (y == 0 || y == 15 || (chiselled && (y == 3 || y == 12)))
        d -= 26;
    else if (y == 1 || y == 14)
        d += 10;
    else if (chiselled && y > 3 && y < 12 && (r == 7 || r == 9))
        d -= 30;
    else if (chiselled && y > 3 && y < 12 && r < 7)
        d += 8;
    return rgb(214 + d, 198 + d, 146 + d);
}

/* Clay: smooth grey-blue with soft darker spots. */
static uint32_t clay(int x, int y)
{
    uint32_t h = hash3((uint32_t)x, (uint32_t)y, 225);
    int d = wobble(h, 6);

    if (hash3((uint32_t)(x / 3), (uint32_t)(y / 3), 226) % 5 == 0)
        d -= 12;
    return rgb(160 + d, 166 + d, 180 + d);
}

/* Packed ice: ice pressed hard, a deeper blue, fine white cracks. */
static uint32_t packed_ice(int x, int y)
{
    uint32_t h = hash3((uint32_t)x, (uint32_t)y, 227);
    int d = wobble(h, 6);

    if ((x * 3 + y * 5) % 13 == 0 || (x * 7 + y) % 17 == 0)
        return rgb(200 + d, 224 + d, 250);
    return rgb(132 + d, 172 + d, 226 + d / 2);
}

/* Obsidian: near black, glints of purple. */
static uint32_t obsidian(int x, int y)
{
    uint32_t h = hash3((uint32_t)x, (uint32_t)y, 228);
    int d = wobble(h, 5);

    if (hash3((uint32_t)(x / 2), (uint32_t)(y / 2), 229) % 6 == 0)
        return rgb(58 + d, 34 + d, 86 + d);
    return rgb(20 + d, 14 + d, 30 + d);
}

/* ---- wool ------------------------------------------------------------ */

static const int k_wool[16][3] = {
    { 234, 236, 236 }, { 240, 118, 19 }, { 189, 68, 179 }, { 58, 175, 217 },
    { 248, 197, 39 },  { 112, 185, 25 }, { 237, 141, 172 }, { 62, 68, 71 },
    { 142, 142, 134 }, { 21, 137, 145 }, { 121, 42, 172 }, { 53, 57, 157 },
    { 114, 71, 40 },   { 84, 109, 27 },  { 160, 39, 34 },  { 30, 31, 36 },
};

/* Wool: its colour in a soft knit, little diagonal stitches. */
static uint32_t wool(int i, int x, int y)
{
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 230 + (uint32_t)i), 6);
    const int *c = k_wool[i];

    if ((x + 2 * y) % 4 == 0)
        d -= 16;
    else if ((x + 2 * y) % 4 == 2)
        d += 8;
    return rgb(c[0] + d, c[1] + d, c[2] + d);
}

/* ---- the lantern ----------------------------------------------------- */

/* The lantern, front on (and the parts mesh_lantern() takes): a handle
 * (rows 1 to 3), a cap (rows 4 and 5, columns 6 to 9) and the body (rows 6
 * to 15, columns 4 to 11): a dark iron frame round warm glowing glass.
 * Clear round it. */
static uint32_t lantern(int x, int y)
{
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 231), 6);

    if (y >= 6 && x >= 4 && x <= 11) {
        if (y == 6 || y == 15 || x == 4 || x == 11 || y == 7 || y == 14)
            return rgb(58 + d, 58 + d, 66 + d);
        return rgb(255, 196 + d - 4 * abs(2 * x - 15), 92 + d - 6 * abs(2 * y - 21));
    }
    if (y >= 4 && y <= 5 && x >= 6 && x <= 9)
        return rgb(74 + d, 74 + d, 84 + d);
    if (y >= 1 && y <= 3 && (x == 6 || x == 9 || (y == 1 && x >= 6 && x <= 9)))
        return rgb(50 + d, 50 + d, 58 + d);
    return CLEAR;
}

uint32_t blocktex_blk_texel(int tile, int x, int y)
{
    static const int k_planks[5][3] = {
        { 206, 190, 135 }, { 120, 88, 54 }, { 72, 48, 24 }, { 168, 120, 84 }, { 180, 96, 54 },
    };

    if (tile >= TILE_BIRCH_PLANKS && tile <= TILE_ACACIA_PLANKS) {
        const int *c = k_planks[tile - TILE_BIRCH_PLANKS];

        return planks(x, y, c[0], c[1], c[2]);
    }
    if (tile >= TILE_OAK_SAPLING && tile <= TILE_ACACIA_SAPLING)
        return sapling_tile(tile - TILE_OAK_SAPLING, x, y);
    if (tile >= TILE_WOOL_WHITE && tile <= TILE_WOOL_BLACK)
        return wool(tile - TILE_WOOL_WHITE, x, y);
    switch (tile) {
    case TILE_BOOKSHELF:            return bookshelf(x, y);
    case TILE_BRICKS:               return bricks(x, y);
    case TILE_STONE_BRICKS:         return stone_bricks(x, y, 0);
    case TILE_MOSSY_STONE_BRICKS:   return stone_bricks(x, y, 1);
    case TILE_CRACKED_STONE_BRICKS: return stone_bricks(x, y, 2);
    case TILE_SMOOTH_STONE:         return smooth_stone(x, y);
    case TILE_CUT_SANDSTONE:        return sandstone_cut(x, y, 0);
    case TILE_CHISELED_SANDSTONE:   return sandstone_cut(x, y, 1);
    case TILE_HAY_SIDE:             return hay(x, y, 0);
    case TILE_HAY_TOP:              return hay(x, y, 1);
    case TILE_PUMPKIN_SIDE:         return pumpkin_side(x, y);
    case TILE_PUMPKIN_FACE:         return pumpkin_face(x, y, 0);
    case TILE_JACK_FACE:            return pumpkin_face(x, y, 1);
    case TILE_MELON_SIDE:           return melon_side(x, y);
    case TILE_CLAY:                 return clay(x, y);
    case TILE_PACKED_ICE:           return packed_ice(x, y);
    case TILE_OBSIDIAN:             return obsidian(x, y);
    case TILE_LANTERN:              return lantern(x, y);
    default:                        return rgb(255, 0, 255);
    }
}
