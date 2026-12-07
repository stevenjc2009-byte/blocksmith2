#include "blocktex_internal.h"

/* The v0.4.0 blocks' second batch of tiles (blocktex_more.c's default
 * lands here), drawn in code, my own pixel art. */

#define CLEAR 0x00000000u /* a cut-out texel: alpha 0 */

static int grain(int x, int y, uint32_t seed, int amount)
{
    return wobble(hash3((uint32_t)x, (uint32_t)y, seed), amount);
}

/* Coal: near-black lumps with sharp pale glints, set in a loose grid of
 * facets, a little darker in the cracks between them. */
static uint32_t coal_block(int x, int y)
{
    int v = 34 + grain(x, y, 400, 5) + blocktex_vnoise(x, y, 4, 9, 401);
    uint32_t h = hash3((uint32_t)x, (uint32_t)y, 402);

    if ((x + (y / 4) * 3) % 8 == 0 || y % 5 == 4)
        v -= 12; /* a crack */
    if (h % 23u == 0)
        v += 46; /* a glint */
    else if (h % 11u == 1)
        v += 16;
    return rgb(v, v, v + 3);
}

/* A dried bundle's side: stalks upright, two texels wide, each its own
 * pale straw or olive, tied with a dark cord twice round. */
static uint32_t bundle_side(int x, int y)
{
    uint32_t k = hash3((uint32_t)(x / 2), 0, 410);
    int d = grain(x, y, 411, 6), r = 196 + (int)(k % 5u) * 4, g = 176 + (int)(k % 7u) * 3;

    if (y == 4 || y == 5 || y == 10 || y == 11)
        return rgb(98 + d, 70 + d, 40 + d); /* the cord */
    if (x % 2 == 0)
        return rgb(r - 22 + d, g - 24 + d, 82 + d); /* a stalk's shade side */
    return rgb(r + d, g + d, 104 + d);
}

/* Its ends: the cut stalks, round, each a ring of straw round a hollow. */
static uint32_t bundle_top(int x, int y)
{
    int cx = x % 4, cy = y % 4, d = grain(x, y, 421, 5);
    bool hole = (cx == 1 || cx == 2) && (cy == 1 || cy == 2);

    if (hole)
        return rgb(104 + d, 86 + d, 50 + d);
    if (cx == 0 || cy == 0)
        return rgb(188 + d, 164 + d, 98 + d);
    return rgb(226 + d, 204 + d, 128 + d);
}

/* Framed glass: a wooden frame two texels wide with a cross of the same
 * wood between four panes of clear glass, a glint in each pane's corner. */
static uint32_t framed_glass(int x, int y)
{
    bool wood = x < 2 || x > 13 || y < 2 || y > 13 || x == 7 || x == 8 || y == 7 || y == 8;
    int d = grain(x, y, 430, 6), lx = (x - 2) % 7, ly = (y - 2) % 7;

    if (wood) {
        if (x == 0 || y == 0)
            d += 16; /* lit on its top and left */
        else if (x == 15 || y == 15)
            d -= 18;
        else if (x == 2 || y == 2 || x == 9 || y == 9)
            d -= 10; /* the shadow of the rim on the pane's side */
        return rgb(160 + d, 120 + d, 72 + d);
    }
    return lx + ly == 2 && lx <= 2 ? rgb(236, 246, 248) : CLEAR;
}

/* A bone block's side: a pale cream with long darker grooves running up it
 * where bones lie side by side, and a lit edge along each groove. */
static uint32_t bone_side(int x, int y)
{
    int d = grain(x, y, 440, 4) + blocktex_vnoise(x, y, 8, 4, 441), g = (x + 2 * ((y / 8) % 2)) % 5;

    if (g == 4)
        return rgb(176 + d, 168 + d, 144 + d); /* the groove */
    if (g == 0)
        d += 10; /* its lit edge */
    return rgb(232 + d, 226 + d, 204 + d);
}

/* Its top: rings round the middle, each a shade off the last, as the cut
 * ends of the bones lie, over a pale ground. */
static uint32_t bone_top(int x, int y)
{
    int dx = x < 8 ? 7 - x : x - 8, dy = y < 8 ? 7 - y : y - 8, ring = dx > dy ? dx : dy;
    int d = grain(x, y, 450, 4);

    if (ring == 0)
        return rgb(130 + d, 118 + d, 92 + d); /* the marrow */
    return ring % 2 ? rgb(238 + d, 232 + d, 212 + d) : rgb(196 + d, 188 + d, 162 + d);
}

/* Podzol's top: rust-brown forest floor, dark needle streaks lying every
 * which way, a few pale flecks of rot. */
static uint32_t podzol_top(int x, int y)
{
    uint32_t h = hash3((uint32_t)x, (uint32_t)y, 460);
    int d = grain(x, y, 461, 8) + blocktex_vnoise(x, y, 5, 8, 462);

    if ((x * 3 + y) % 7 == 0 && h % 3u != 0)
        d -= 24; /* a needle, slanting */
    else if ((x + y * 2) % 11 == 3 && h % 4u == 0)
        d -= 18;
    if (h % 17u == 1)
        return rgb(176 + d / 2, 150 + d / 2, 112 + d / 2); /* a fleck of rot */
    return rgb(104 + d, 72 + d * 8 / 10, 40 + d / 2);
}

/* Its side: dirt, under a ragged rim of the same forest floor. */
static uint32_t podzol_side(int x, int y)
{
    int depth = 3 + (int)(hash3((uint32_t)x, 0, 465) % 3u);

    return y < depth ? podzol_top(x, y) : blocktex_dirt_texel(x, y + 7);
}

/* Coarse dirt: dirt gone grey and gritty, thick with pale gravel chips and
 * the odd dark pit. */
static uint32_t coarse_dirt(int x, int y)
{
    uint32_t h = hash3((uint32_t)x, (uint32_t)y, 470);
    int d = grain(x, y, 471, 10);

    if (h % 5u == 0)
        return rgb(168 + d, 160 + d, 150 + d); /* a chip of gravel */
    if (h % 5u == 1)
        return rgb(120 + d, 114 + d, 108 + d);
    if ((h >> 9) % 11u == 0)
        d -= 30; /* a pit */
    return rgb(118 + d, 94 + d * 8 / 10, 70 + d * 6 / 10);
}

/* Mud: smooth, dark and wet; slick sheens lie in streaks over soft blotches. */
static uint32_t mud(int x, int y)
{
    int v = grain(x, y, 480, 3) + blocktex_vnoise(x, y, 6, 10, 481);
    uint32_t h = hash3((uint32_t)x, (uint32_t)y, 482);

    if (y % 6 == 2 && (x + y / 6 * 5) % 9 < 4)
        v += 16; /* a sheen */
    if (h % 31u == 0)
        v -= 14;
    return rgb(66 + v, 50 + v * 9 / 10, 46 + v * 8 / 10);
}

/* Moss: a thick green pile, tufts darker in the folds and pale at the tips,
 * with a few yellow-green sprigs. */
static uint32_t moss_block(int x, int y)
{
    uint32_t h = hash3((uint32_t)x, (uint32_t)y, 490);
    int v = grain(x, y, 491, 8) + blocktex_vnoise(x, y, 3, 18, 492);

    if (h % 13u == 0)
        return rgb(150 + v / 2, 176 + v / 2, 72 + v / 3); /* a sprig */
    if (h % 7u == 1)
        v -= 22;
    return rgb(72 + v / 2, 112 + v, 40 + v / 3);
}

/* A glow crystal: a faceted cyan body lit from inside, bright in the heart
 * and dark in the seams between its facets. */
static uint32_t glow_crystal(int x, int y)
{
    int dx = x < 8 ? 7 - x : x - 8, dy = y < 8 ? 7 - y : y - 8, heart = 15 - (dx > dy ? dx : dy) * 2;
    int facet = (x + y) / 5 + (x - y + 16) / 5; /* diagonal bands */
    int v = heart * 5 + (facet % 3) * 14 + grain(x, y, 500, 6);

    if ((x + y) % 5 == 0 || (x - y + 16) % 5 == 0)
        v -= 34; /* a seam */
    if (hash3((uint32_t)x, (uint32_t)y, 501) % 19u == 0)
        v += 40; /* a spark */
    return rgb(64 + v / 2, 140 + v, 150 + v);
}

uint32_t blocktex_more2_texel(int tile, int x, int y)
{
    switch (tile) {
    case TILE_COAL_BLOCK: return coal_block(x, y);
    case TILE_CANE_BUNDLE_SIDE: return bundle_side(x, y);
    case TILE_CANE_BUNDLE_TOP: return bundle_top(x, y);
    case TILE_FRAMED_GLASS: return framed_glass(x, y);
    case TILE_BONE_BLOCK_SIDE: return bone_side(x, y);
    case TILE_BONE_BLOCK_TOP: return bone_top(x, y);
    case TILE_PODZOL_TOP: return podzol_top(x, y);
    case TILE_PODZOL_SIDE: return podzol_side(x, y);
    case TILE_COARSE_DIRT: return coarse_dirt(x, y);
    case TILE_MUD: return mud(x, y);
    case TILE_MOSS_BLOCK: return moss_block(x, y);
    case TILE_GLOW_CRYSTAL: return glow_crystal(x, y);
    default: return blocktex_more3_texel(tile, x, y);
    }
}
