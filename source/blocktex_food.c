#include <stdbool.h>

#include "blocktex_internal.h"

/* Row 6-01's food icons (item.h), drawn in code like the tiles: never on a
 * block, see-through round them (alpha 0) like the apple and the items.
 * Raw pork (row 6-01d), cooked pork (6-01e), raw and cooked beef (6-01f),
 * raw and cooked mutton (6-01g). */

#define CLEAR 0x00000000u /* a cut-out texel: alpha 0 */

/* Pork: a tilted oval cut of meat, a rind round its upper left edge and
 * two thin streaks of fat across it, a little uneven: pink and pale raw,
 * browned cooked. */
static uint32_t pork(int x, int y, bool cooked)
{
    /* u along the cut (bottom left to top right), v across it, texels
     * from the middle of the tile. */
    float px = (float)x + 0.5f - 8.0f, py = (float)y + 0.5f - 8.0f;
    float u = (px - py) * 0.7071f, v = (px + py) * 0.7071f;
    float e = (u * u) / (7.0f * 7.0f) + (v * v) / (4.6f * 4.6f);
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 613), 8);
    float sv;

    if (e > 1.0f)
        return CLEAR;
    if (e > 0.62f && v < 0.0f) /* the rind, on the top-left side */
        return cooked ? rgb(196 + d / 2, 150 + d, 96 + d) : rgb(236 + d / 2, 206 + d, 190 + d);
    sv = v - u * 0.18f;
    if ((sv > -0.6f && sv < 0.4f) || (sv > 2.2f && sv < 2.9f)) /* fat streaks */
        return cooked ? rgb(214 + d / 2, 172 + d, 120 + d) : rgb(240 + d / 2, 196 + d, 186 + d);
    if (e > 0.8f) /* the edge of the meat, a little darker */
        return cooked ? rgb(110 + d, 62 + d, 34 + d) : rgb(186 + d, 82 + d, 88 + d);
    return cooked ? rgb(160 + d, 98 + d, 56 + d) : rgb(222 + d / 2, 112 + d, 118 + d);
}

/* Beef (row 6-01f): a broad steak, wider than tall and a little lopsided,
 * dark red with thin wavy streaks of white fat raw; browned with darker
 * grill lines across it cooked. */
static uint32_t beef(int x, int y, bool cooked)
{
    float px = (float)x + 0.5f - 8.0f, py = (float)y + 0.5f - 8.5f;
    float rx = px < 0.0f ? 6.5f : 7.2f;
    float e = (px * px) / (rx * rx) + (py * py) / (5.2f * 5.2f);
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 617), 8);
    int wave = (y + wobble(hash3((uint32_t)(x / 3), 0, 618), 1)) % 5;

    if (e > 1.0f)
        return CLEAR;
    if (e > 0.78f) /* the edge, darker */
        return cooked ? rgb(86 + d, 48 + d, 28 + d) : rgb(128 + d, 28 + d, 32 + d);
    if (cooked)
        return (x + y) % 5 == 0 ? rgb(70 + d, 38 + d, 22 + d) : rgb(150 + d, 90 + d, 52 + d);
    if (wave == 0 && (x + y) % 3 != 0) /* fat */
        return rgb(236 + d / 2, 214 + d, 206 + d);
    return rgb(178 + d, 42 + d, 46 + d);
}

/* Mutton (row 6-01g): a round chop up and to the right, a pale rim of fat
 * round it, and a cream bone poking out at the lower left with a knob on
 * its end; pink-red raw, browned cooked (the bone stays cream). */
static uint32_t mutton(int x, int y, bool cooked)
{
    float px = (float)x + 0.5f - 9.5f, py = (float)y + 0.5f - 6.5f;
    float e = (px * px + py * py) / (5.6f * 5.6f);
    float kx = (float)x + 0.5f - 2.5f, ky = (float)y + 0.5f - 13.5f;
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 619), 8);
    bool bone = (x + y >= 13 && x + y <= 16 && x >= 2 && x <= 6 && y >= 9 && y <= 13) ||
                kx * kx + ky * ky <= 2.3f;

    if (e <= 1.0f) {
        if (e > 0.72f) /* the fat rim */
            return cooked ? rgb(206 + d / 2, 160 + d, 104 + d) : rgb(240 + d / 2, 214 + d, 200 + d);
        return cooked ? rgb(140 + d, 82 + d, 46 + d) : rgb(206 + d, 78 + d, 84 + d);
    }
    if (bone)
        return rgb(232 + d / 2, 224 + d / 2, 196 + d);
    return CLEAR;
}

uint32_t blocktex_food_texel(int tile, int x, int y)
{
    switch (tile) {
    case TILE_RAW_PORK:
        return pork(x, y, false);
    case TILE_COOKED_PORK: /* row 6-01e: browned */
        return pork(x, y, true);
    case TILE_RAW_BEEF: /* row 6-01f */
        return beef(x, y, false);
    case TILE_COOKED_BEEF:
        return beef(x, y, true);
    case TILE_RAW_MUTTON: /* row 6-01g */
        return mutton(x, y, false);
    case TILE_COOKED_MUTTON:
        return mutton(x, y, true);
    default:
        return CLEAR;
    }
}
