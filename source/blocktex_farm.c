#include <math.h>
#include <stdbool.h>

#include "blocktex_internal.h"

/* Row 6-03's farming tiles (blocktex.h), drawn in code like the rest:
 * farmland's furrowed top (wholly solid); wheat in its four stages, cut
 * out round the stalks like the other plants; and the icons of seeds,
 * wheat and bread, see-through round them like the other items. */

#define CLEAR 0x00000000u /* a cut-out texel: alpha 0 */

/* Farmland: dark damp earth in ridges along the tile, a furrow under each
 * ridge's lit top, a few crumbs. */
static uint32_t farmland(int x, int y)
{
    uint32_t h = hash3((uint32_t)x, (uint32_t)y, 642);
    int d = wobble(h, 8);

    if (y % 4 == 3) /* a furrow */
        return rgb(64 + d, 42 + d, 26 + d / 2);
    if (y % 4 == 0) /* a ridge's lit top */
        return rgb(124 + d, 88 + d, 58 + d / 2);
    if ((h >> 12) % 11 == 0) /* a crumb */
        return rgb(76 + d, 52 + d, 32 + d / 2);
    return rgb(100 + d, 68 + d, 44 + d / 2);
}

/* Wheat at stage 0 (just planted) to 3 (ripe): stalks from the bottom
 * edge, gaps between them, taller each stage and each its own height; from
 * stage 2 ears at their tops, green going gold, all gold when ripe. */
static uint32_t wheat(int stage, int x, int y)
{
    static const int tall[4] = { 5, 8, 11, 14 };
    int top = 16 - tall[stage] + (int)(hash3((uint32_t)x, 0, 640) % 3);
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 641), 8);
    bool grain = ((x + y) & 1) == 0;

    if (x % 3 == 2 || y < top)
        return CLEAR;
    if (stage >= 2 && y < top + 4) { /* the ears */
        if (stage == 3)
            return grain ? rgb(220 + d, 184 + d, 88 + d / 2) : rgb(172 + d, 132 + d, 52 + d / 2);
        return grain ? rgb(168 + d, 182 + d, 76 + d / 2) : rgb(122 + d, 152 + d, 56 + d / 2);
    }
    if (stage == 3)
        return rgb(196 + d, 168 + d, 92 + d / 2); /* a golden stalk */
    return rgb(72 + stage * 18 + d, 156 + d, 52 + d / 2);
}

/* Seeds: seven small green-brown grains scattered over the tile, each two
 * texels square, lit at its top left and shaded at its bottom right. */
static uint32_t seeds(int x, int y)
{
    static const int at[7][2] = { { 3, 9 }, { 6, 4 }, { 9, 8 }, { 12, 3 }, { 5, 12 }, { 10, 12 }, { 12, 8 } };
    int k, d = wobble(hash3((uint32_t)x, (uint32_t)y, 643), 6);

    for (k = 0; k < 7; k++) {
        int dx = x - at[k][0], dy = y - at[k][1];

        if (dx < 0 || dy < 0 || dx > 1 || dy > 1)
            continue;
        if (dx == 0 && dy == 0)
            return rgb(170 + d, 196 + d, 100 + d / 2);
        if (dx == 1 && dy == 1)
            return rgb(84 + d, 104 + d, 40 + d / 2);
        return rgb(126 + d, 156 + d, 70 + d / 2);
    }
    return CLEAR;
}

/* How far (px, py) is from the segment a..b, and where along it (0 at a,
 * 1 at b) the nearest point is. */
static float seg_dist(float px, float py, float ax, float ay, float bx, float by, float *t)
{
    float ux = bx - ax, uy = by - ay, s = ((px - ax) * ux + (py - ay) * uy) / (ux * ux + uy * uy);
    float dx, dy;

    s = s < 0.0f ? 0.0f : s > 1.0f ? 1.0f : s;
    dx = px - (ax + ux * s);
    dy = py - (ay + uy * s);
    *t = s;
    return sqrtf(dx * dx + dy * dy);
}

/* Wheat (the item): three stalks fanning up and right from a bound foot
 * at the bottom left, a gold ear on each, a brown twine round the bundle. */
static uint32_t sheaf(int x, int y)
{
    static const float tip[3][2] = { { 9.5f, 2.5f }, { 12.0f, 3.5f }, { 13.5f, 6.5f } };
    float px = (float)x + 0.5f, py = (float)y + 0.5f, best = 99.0f, bt = 0.0f, t;
    int k, d = wobble(hash3((uint32_t)x, (uint32_t)y, 644), 8);

    for (k = 0; k < 3; k++) {
        float dist = seg_dist(px, py, 3.5f, 14.0f, tip[k][0], tip[k][1], &t);

        if (dist < best) {
            best = dist;
            bt = t;
        }
    }
    if (bt > 0.62f && best <= 1.4f) /* an ear */
        return ((x + y) & 1) ? rgb(220 + d, 184 + d, 90 + d / 2) : rgb(176 + d, 134 + d, 54 + d / 2);
    if (bt >= 0.28f && bt <= 0.38f && best <= 1.3f) /* the twine */
        return rgb(118 + d, 82 + d, 42 + d / 2);
    if (best <= 0.75f) /* a stalk */
        return rgb(198 + d, 168 + d, 94 + d / 2);
    return CLEAR;
}

/* Bread: a loaf, wider than tall, a dark crust at its edge, its top
 * lighter with three slanting cuts across it. */
static uint32_t bread(int x, int y)
{
    float px = (float)x + 0.5f - 8.0f, py = (float)y + 0.5f - 9.0f;
    float e = (px * px) / (6.8f * 6.8f) + (py * py) / (4.4f * 4.4f);
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 645), 8);

    if (e > 1.0f)
        return CLEAR;
    if (e > 0.78f) /* the crust's edge */
        return rgb(120 + d, 70 + d, 30 + d / 2);
    if (py < 0.5f && (x - y + 32) % 5 == 0 && x >= 3 && x <= 12) /* a cut */
        return rgb(150 + d, 96 + d, 44 + d / 2);
    if (py < -0.5f) /* the top, lighter */
        return rgb(214 + d, 158 + d, 80 + d / 2);
    return rgb(184 + d, 124 + d, 58 + d / 2);
}

uint32_t blocktex_farm_texel(int tile, int x, int y)
{
    switch (tile) {
    case TILE_FARMLAND: return farmland(x, y);
    case TILE_SEEDS:    return seeds(x, y);
    case TILE_WHEAT:    return sheaf(x, y);
    case TILE_BREAD:    return bread(x, y);
    default:
        if (tile >= TILE_WHEAT_0 && tile <= TILE_WHEAT_3)
            return wheat(tile - TILE_WHEAT_0, x, y);
        return CLEAR;
    }
}
