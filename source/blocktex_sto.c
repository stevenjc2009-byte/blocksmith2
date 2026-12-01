#include <math.h>
#include <stdbool.h>

#include "blocktex_internal.h"

/* sto-'s tiles (blocktex.h), drawn in code like the rest: the barrel and
 * the enchanting table, wholly solid; the fishing rod, string, raw and
 * cooked fish and the bobber, see-through round them (alpha 0) like the
 * other items. */

#define CLEAR 0x00000000u /* a cut-out texel: alpha 0 */

/* Oak staves running up the barrel, a dark seam between each pair. */
static uint32_t stave(int x, int y)
{
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 701), 7);
    int grain = wobble(hash3((uint32_t)x, (uint32_t)(y / 3), 702), 6);

    if (x % 4 == 0)
        return rgb(84 + d / 2, 56 + d / 2, 30 + d / 3); /* the seam */
    return rgb(150 + d + grain, 106 + d + grain, 62 + d / 2);
}

/* The barrel's side: staves under two dark iron hoops (rows 2 and 3, 12
 * and 13), a rivet on each. */
static uint32_t barrel_side(int x, int y)
{
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 703), 6);

    if (y == 2 || y == 3 || y == 12 || y == 13) {
        if (x == 7 && (y == 3 || y == 13))
            return rgb(150 + d, 150 + d, 156 + d); /* the rivets */
        return y == 2 || y == 12 ? rgb(78 + d, 78 + d, 84 + d) : rgb(52 + d, 52 + d, 58 + d);
    }
    return stave(x, y);
}

/* The lid: boards across in a dark rim, a round bung in the middle. */
static uint32_t barrel_top(int x, int y)
{
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 704), 6);
    float dx = (float)x - 7.5f, dy = (float)y - 7.5f;

    if (x == 0 || y == 0 || x == 15 || y == 15)
        return rgb(60 + d, 60 + d, 66 + d); /* the iron rim */
    if (x == 1 || y == 1 || x == 14 || y == 14)
        return rgb(96 + d, 66 + d, 36 + d / 2);
    if (dx * dx + dy * dy < 4.0f)
        return rgb(70 + d, 46 + d, 24 + d / 2); /* the bung */
    if (y % 5 == 0)
        return rgb(100 + d, 70 + d, 40 + d / 2); /* between the boards */
    return rgb(168 + d, 124 + d, 74 + d / 2);
}

/* The enchanting table's top: a deep red cloth, its edge dark, an open
 * book (cream pages, a dark spine down column 7) in the middle. */
static uint32_t enchant_top(int x, int y)
{
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 705), 8);

    if (x == 0 || y == 0 || x == 15 || y == 15)
        return rgb(40 + d / 2, 20 + d / 2, 44 + d / 2); /* the stone under the cloth */
    if (x >= 3 && x <= 12 && y >= 4 && y <= 11) {
        if (x == 7 || x == 8)
            return rgb(70 + d, 30 + d, 20 + d); /* the spine */
        if (y == 4 || y == 11 || x == 3 || x == 12)
            return rgb(120 + d, 60 + d, 30 + d); /* the cover */
        if (y % 2 == 0 && x != 4 && x != 11)
            return rgb(90 + d, 80 + d, 120 + d); /* lines of writing */
        return rgb(232 + d / 2, 222 + d / 2, 190 + d);
    }
    return rgb(150 + d, 28 + d / 2, 36 + d / 2);
}

/* The side: the cloth's hem over the top rows, then dark purple stone with
 * a few bright glints. */
static uint32_t enchant_side(int x, int y)
{
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 706), 8);

    if (y <= 2)
        return y == 2 ? rgb(110 + d, 18 + d / 2, 28 + d / 2) : rgb(150 + d, 28 + d / 2, 36 + d / 2);
    if (hash3((uint32_t)x, (uint32_t)y, 707) % 23 == 0)
        return rgb(190 + d, 120 + d, 230 + d / 2); /* a glint */
    return rgb(34 + d, 22 + d, 46 + d);
}

/* Distance from (px, py) to the segment (ax, ay)-(bx, by). */
static float seg(float px, float py, float ax, float ay, float bx, float by)
{
    float ux = bx - ax, uy = by - ay, t = ((px - ax) * ux + (py - ay) * uy) / (ux * ux + uy * uy);
    float qx, qy;

    t = t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
    qx = ax + ux * t - px;
    qy = ay + uy * t - py;
    return sqrtf(qx * qx + qy * qy);
}

/* The rod: a stick from the bottom left up to the top right, its line
 * hanging from the tip down the right side to a small hook. */
static uint32_t rod(int x, int y)
{
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 708), 10);
    float px = (float)x + 0.5f, py = (float)y + 0.5f;

    if (seg(px, py, 1.5f, 14.5f, 12.5f, 2.5f) < 0.8f)
        return x + y < 10 ? rgb(120 + d, 84 + d, 46 + d) : rgb(150 + d, 106 + d, 60 + d);
    if (x == 13 && y >= 2 && y <= 11)
        return rgb(214 + d / 2, 214 + d / 2, 206 + d); /* the line */
    if ((y == 12 && (x == 13 || x == 12)) || (y == 11 && x == 12))
        return rgb(150 + d, 150 + d, 160 + d); /* the hook */
    return CLEAR;
}

/* String: a loose pale coil, a wave across the tile twice. */
static uint32_t string_icon(int x, int y)
{
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 709), 10);
    float w1 = 5.0f + 2.0f * sinf((float)x * 0.9f), w2 = 10.0f + 2.0f * sinf((float)x * 0.9f + 2.0f);

    if (x < 2 || x > 13)
        return CLEAR;
    if (fabsf((float)y + 0.5f - w1) < 0.8f || fabsf((float)y + 0.5f - w2) < 0.8f)
        return rgb(226 + d / 2, 224 + d / 2, 214 + d);
    if (x == 13 && y > (int)w1 && y < (int)w2)
        return rgb(200 + d, 198 + d, 188 + d); /* the turn between them */
    return CLEAR;
}

/* A fish side on, head to the right: an oval body, a forked tail on the
 * left, a fin on top, an eye; grey-blue raw, browned cooked. */
static uint32_t fish(int x, int y, bool cooked)
{
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 710), 8);
    float px = (float)x + 0.5f - 9.0f, py = (float)y + 0.5f - 8.0f;
    float e = (px * px) / (5.5f * 5.5f) + (py * py) / (3.6f * 3.6f);
    bool tail = x >= 1 && x <= 4 && fabsf(py) <= (float)(5 - x) * 0.9f + 0.6f && fabsf(py) > 0.2f;

    if (x == 12 && y == 7)
        return rgb(20, 20, 24); /* the eye */
    if (e <= 1.0f) {
        if (py > 1.5f)
            return cooked ? rgb(196 + d, 150 + d, 96 + d) : rgb(214 + d / 2, 222 + d / 2, 226 + d / 2);
        if (e > 0.75f)
            return cooked ? rgb(96 + d, 56 + d, 30 + d) : rgb(70 + d, 96 + d, 124 + d);
        return cooked ? rgb(168 + d, 104 + d, 58 + d) : rgb(116 + d, 148 + d, 172 + d);
    }
    if (tail || (y == 4 && x >= 7 && x <= 10))
        return cooked ? rgb(120 + d, 70 + d, 38 + d) : rgb(84 + d, 112 + d, 140 + d);
    return CLEAR;
}

/* The bobber: a ball, red over white, in a dark edge, clear round it. */
static uint32_t bobber(int x, int y)
{
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 711), 8);
    float px = (float)x + 0.5f - 8.0f, py = (float)y + 0.5f - 8.5f;
    float r2 = px * px + py * py;

    if (x == BLOCKTEX_BOBBER_LINE_X && y == BLOCKTEX_BOBBER_LINE_Y)
        return rgb(36, 36, 40); /* the line's texel, its eye on top */
    if (r2 > 25.0f)
        return CLEAR;
    if (r2 > 16.0f)
        return rgb(36 + d / 2, 36 + d / 2, 40 + d / 2);
    if (py < 0.0f)
        return px < -1.0f && py < -2.0f ? rgb(250, 140 + d, 140 + d) : rgb(210 + d, 36 + d, 36 + d);
    return rgb(236 + d / 2, 236 + d / 2, 230 + d / 2);
}

uint32_t blocktex_sto_texel(int tile, int x, int y)
{
    switch (tile) {
    case TILE_BARREL_SIDE:  return barrel_side(x, y);
    case TILE_BARREL_TOP:   return barrel_top(x, y);
    case TILE_ENCHANT_TOP:  return enchant_top(x, y);
    case TILE_ENCHANT_SIDE: return enchant_side(x, y);
    case TILE_FISHING_ROD:  return rod(x, y);
    case TILE_STRING:       return string_icon(x, y);
    case TILE_RAW_FISH:     return fish(x, y, false);
    case TILE_COOKED_FISH:  return fish(x, y, true);
    default:                return bobber(x, y);
    }
}
