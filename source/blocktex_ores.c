#include <stdbool.h>

#include "blocktex_internal.h"
#include "water_anim.h"

/* cav- group: the ores and lava (cave gen, caves.h and ores.h), and the
 * icons of what they give: coal, the iron and gold ingots, the diamond
 * and the iron pickaxe. Drawn in code like every other tile. */

#define CLEAR 0x00000000u /* a cut-out texel: alpha 0 */

/* Stone, as blocktex.c draws it (the same hashes, so an ore's stone is
 * stone's own). */
static uint32_t stone(int x, int y)
{
    uint32_t h = hash3((uint32_t)x, (uint32_t)y, 3);
    uint32_t patch = hash3((uint32_t)(x / 4), (uint32_t)(y / 3), 4);
    int v = 124 + wobble(h, 12);

    if (patch % 4 == 0)
        v -= 22;
    return rgb(v, v, v + 2);
}

/* Is texel (x, y) in one of an ore's flecks: five small clumps, set by
 * the ore's seed, each two or three texels across? 2 for a lit texel of
 * one, 1 for its shade, 0 for none. */
static int fleck(int x, int y, uint32_t seed)
{
    int k;

    for (k = 0; k < 5; k++) {
        uint32_t h = hash3((uint32_t)k, seed, 61);
        int cx = 2 + (int)(h % 12), cy = 2 + (int)((h >> 8) % 12);
        int dx = x - cx, dy = y - cy;

        if (dx >= -1 && dx <= 1 && dy >= -1 && dy <= 1 && (dx == 0 || dy == 0 || (h >> 16) % 3 == 0))
            return dx + dy < 0 ? 2 : 1;
    }
    return 0;
}

static uint32_t ore(int x, int y, uint32_t seed, int r, int g, int b)
{
    int f = fleck(x, y, seed);
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, seed + 1), 10);

    if (f == 0)
        return stone(x, y);
    if (f == 2)
        return rgb(r + 30 + d, g + 30 + d, b + 30 + d);
    return rgb(r + d, g + d, b + d);
}

/* Still lava: bright orange, yellow where it is hottest, a dark red crust
 * in a few thin cracks. Its picture 0 (fxi-: blocktex_lava_texel() moves it). */
static uint32_t lava(int x, int y)
{
    uint32_t h = hash3((uint32_t)x, (uint32_t)y, 71);
    uint32_t blob = hash3((uint32_t)(x / 3), (uint32_t)(y / 3), 72);
    int d = wobble(h, 10);

    if (blob % 7 == 0 && (h >> 10) % 3 != 0)
        return rgb(120 + d, 30 + d / 2, 10); /* crust */
    if (blob % 3 == 0)
        return rgb(255, 210 + d, 70 + d); /* hottest */
    return rgb(235 + d, 110 + d, 20 + d / 2);
}

/* fxi-: lava moves as water does (water_anim.h), slowly: its hot glow
 * drifts down a texel a picture and its crust slides the other way across,
 * both coming back in round the tile, so picture 0 is lava() and it loops. */
uint32_t blocktex_lava_texel(int frame, int x, int y)
{
    int f = frame & (WATER_ANIM_FRAMES - 1);
    int hy = (y - f) & (BLOCKTEX_TILE - 1), cx = (x + f) & (BLOCKTEX_TILE - 1);
    uint32_t h = hash3((uint32_t)x, (uint32_t)hy, 71), blob = hash3((uint32_t)(x / 3), (uint32_t)(hy / 3), 72);
    uint32_t ch = hash3((uint32_t)cx, (uint32_t)y, 71), cblob = hash3((uint32_t)(cx / 3), (uint32_t)(y / 3), 72);
    int d = wobble(h, 10), cd = wobble(ch, 10);

    if (cblob % 7 == 0 && (ch >> 10) % 3 != 0)
        return rgb(120 + cd, 30 + cd / 2, 10); /* crust */
    if (blob % 3 == 0)
        return rgb(255, 210 + d, 70 + d); /* hottest */
    return rgb(235 + d, 110 + d, 20 + d / 2);
}

/* A coal lump: dark and rounded, a few glints, outlined. */
static bool lump(int x, int y)
{
    float dx = ((float)x + 0.5f - 8.0f) / 5.8f, dy = ((float)y + 0.5f - 8.5f) / 5.2f;
    float edge = 1.0f - (float)((hash3((uint32_t)x, (uint32_t)y, 73) >> 8) % 3) * 0.1f;

    return x >= 0 && y >= 0 && x < BLOCKTEX_TILE && y < BLOCKTEX_TILE && dx * dx + dy * dy <= edge;
}

static uint32_t coal(int x, int y)
{
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 74), 5);
    int lit = (int)((16.0f - (float)(x + y)) * 1.2f);

    if (!lump(x, y))
        return lump(x - 1, y) || lump(x + 1, y) || lump(x, y - 1) || lump(x, y + 1) ? rgb(6, 6, 8) : CLEAR;
    if ((hash3((uint32_t)x, (uint32_t)y, 75) >> 10) % 7 == 0)
        return rgb(80 + d, 80 + d, 90 + d); /* a glint */
    return rgb(26 + lit + d, 26 + lit + d, 30 + lit + d);
}

/* An ingot: a bar seen from above at a slant, its top lighter than its
 * front, outlined dark. */
static int bar(int x, int y)
{
    if (y >= 6 && y <= 8 && x >= 4 + (8 - y) && x <= 12 + (8 - y) - 1)
        return 2; /* the top */
    if (y >= 9 && y <= 11 && x >= 2 && x <= 12)
        return 1; /* the front */
    return 0;
}

static uint32_t ingot(int x, int y, int r, int g, int b)
{
    int p = bar(x, y), d = wobble(hash3((uint32_t)x, (uint32_t)y, 76), 6);

    if (p == 0)
        return (bar(x - 1, y) || bar(x + 1, y) || bar(x, y - 1) || bar(x, y + 1)) ? rgb(r / 4, g / 4, b / 4)
                                                                               : CLEAR;
    if (p == 2)
        return rgb(r + 25 + d, g + 25 + d, b + 25 + d);
    return rgb(r - 20 + d, g - 20 + d, b - 20 + d);
}

/* A diamond: a cut gem, a pale cyan top and darker facets below. */
static int gem(int x, int y)
{
    int ax = x < 8 ? 7 - x : x - 8;

    if (y >= 4 && y <= 6 && ax <= 2 + (y - 4) * 2)
        return 2;
    if (y >= 7 && y <= 13 && ax <= 7 - (y - 7))
        return 1;
    return 0;
}

static uint32_t diamond(int x, int y)
{
    int p = gem(x, y), d = wobble(hash3((uint32_t)x, (uint32_t)y, 77), 8);

    if (p == 0)
        return (gem(x - 1, y) || gem(x + 1, y) || gem(x, y - 1) || gem(x, y + 1)) ? rgb(16, 60, 64) : CLEAR;
    if (p == 2)
        return rgb(190 + d, 250, 245 + d / 2);
    return (x + y) % 4 == 0 ? rgb(210 + d, 255, 250) : rgb(60 + d, 200 + d, 200 + d);
}

uint32_t blocktex_ore_texel(int tile, int x, int y)
{
    switch (tile) {
    case TILE_COAL_ORE:    return ore(x, y, 81, 20, 20, 24);
    case TILE_IRON_ORE:    return ore(x, y, 82, 200, 160, 130);
    case TILE_GOLD_ORE:    return ore(x, y, 83, 230, 190, 40);
    case TILE_DIAMOND_ORE: return ore(x, y, 84, 80, 220, 215);
    case TILE_LAVA:        return lava(x, y);
    case TILE_COAL:        return coal(x, y);
    case TILE_IRON_INGOT:  return ingot(x, y, 200, 200, 204);
    case TILE_GOLD_INGOT:  return ingot(x, y, 235, 190, 50);
    case TILE_DIAMOND:     return diamond(x, y);
    case TILE_IRON_PICKAXE: return blocktex_item_texel(tile, x, y); /* drawn with the other tools */
    default:               return rgb(255, 0, 255);
    }
}
