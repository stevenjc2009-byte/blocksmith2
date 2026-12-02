#include "blocktex_internal.h"

#include "circ.h"

/* circ-: the circuit group's tiles (TILE_CIRC_FIRST .. TILE_CIRC_END - 1,
 * spare tiles), my own pixel art drawn in code. Every texel is solid. */

/* Stone, as blocktex.c draws it (blocktex_ores.c's hashes). */
static uint32_t stone(int x, int y)
{
    uint32_t h = hash3((uint32_t)x, (uint32_t)y, 3);
    int v = 124 + wobble(h, 12);

    if (hash3((uint32_t)(x / 4), (uint32_t)(y / 3), 4) % 4 == 0)
        v -= 22;
    return rgb(v, v, v + 2);
}

/* Red ore: stone with six red grains, each a texel or two lit on its top
 * left, set by a hash of its own. */
static uint32_t red_ore(int x, int y)
{
    int k;

    for (k = 0; k < 6; k++) {
        uint32_t h = hash3((uint32_t)k, 9, 207);
        int dx = x - (1 + (int)(h % 13)), dy = y - (1 + (int)((h >> 8) % 13));

        if (dx >= 0 && dx <= 1 && dy >= 0 && dy <= 1 && (dx == 0 || dy == 0 || (h >> 20) % 2))
            return dx + dy == 0 ? rgb(250, 70, 60) : rgb(170, 24, 20);
    }
    return stone(x, y);
}

/* Red dust: a deep red with brighter grains (the mesh's shade darkens it
 * the less power it has). */
static uint32_t red_dust(int x, int y)
{
    uint32_t h = hash3((uint32_t)x, (uint32_t)y, 211);
    int d = wobble(h, 18);

    if (h % 7 == 0)
        return rgb(255, 90 + d, 80 + d);
    return rgb(200 + d, 20 + d / 2, 16 + d / 2);
}

/* A red torch's side: its red head over the top seven rows, a brown stick
 * below. */
static uint32_t red_torch(int x, int y)
{
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 213), 10);

    if (y <= 6)
        return y == 2 || x == 6 ? rgb(255, 120 + d, 90) : rgb(210 + d, 30, 24);
    return rgb(110 + d, 78 + d, 44 + d / 2);
}

/* A lever's side: a grey stone foot on the bottom four rows, a wooden
 * handle above. */
static uint32_t lever(int x, int y)
{
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 217), 10);

    if (y >= 12)
        return y == 12 ? rgb(150 + d, 150 + d, 152 + d) : rgb(110 + d, 110 + d, 112 + d);
    return rgb(140 + d, 104 + d, 60 + d / 2);
}

/* A lamp: a dark wooden frame two texels wide and a cross of it through
 * the middle, four panes of glass in it; dull amber off, a warm white on. */
static uint32_t lamp(int x, int y, bool lit)
{
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 219), 8);

    if (x <= 1 || x >= 14 || y <= 1 || y >= 14 || x == 7 || x == 8 || y == 7 || y == 8)
        return rgb(84 + d, 56 + d, 34 + d / 2);
    if (lit)
        return (x + y) % 5 == 0 ? rgb(255, 255, 230) : rgb(250 + d, 214 + d, 130 + d);
    return (x + y) % 5 == 0 ? rgb(150, 110, 70) : rgb(110 + d, 70 + d, 40 + d / 2);
}

/* A repeater's top: smooth grey stone, a red line from back to front down
 * the middle (under its two torches) ending in an arrow at the -x side,
 * the side it gives power out of. */
static uint32_t repeater(int x, int y)
{
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 223), 5), a = y < 8 ? 7 - y : y - 8;

    if ((y == 7 || y == 8) && x >= 1 && x <= 14)
        return rgb(200 + d, 28, 22);
    if (x >= 1 && x <= 5 && a <= 5 - x)
        return rgb(170 + d, 24, 20);
    return x == 0 || y == 0 || x == 15 || y == 15 ? rgb(130 + d, 130 + d, 132 + d) : rgb(168 + d, 168 + d, 170 + d);
}

/* A repeater's sides: the slab's grey on the bottom two rows, its torches'
 * red above. */
static uint32_t repeater_side(int x, int y)
{
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 227), 6);

    if (y >= 14)
        return rgb(150 + d, 150 + d, 152 + d);
    return rgb(205 + d, 32, 24);
}

uint32_t blocktex_circ_texel(int tile, int x, int y)
{
    switch (tile) {
    case TILE_RED_ORE:       return red_ore(x, y);
    case TILE_RED_DUST:      return red_dust(x, y);
    case TILE_RED_TORCH:     return red_torch(x, y);
    case TILE_LEVER:         return lever(x, y);
    case TILE_LAMP:          return lamp(x, y, false);
    case TILE_LAMP_LIT:      return lamp(x, y, true);
    case TILE_REPEATER:      return repeater(x, y);
    case TILE_REPEATER_SIDE: return repeater_side(x, y);
    default:                 return 0xFF00FFFFu;
    }
}
