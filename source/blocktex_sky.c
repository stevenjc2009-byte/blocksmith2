#include <math.h>
#include <stdbool.h>

#include "blocktex_internal.h"

/* The sun and the moon's phases at 32 x 32 (blocktex.h; overnight 11-30:
 * lighting), drawn in code like every other picture: each fills a 2 x 2
 * block of tiles that no block uses. The sun, at rows 12 and 13, columns 14
 * and 15; moon phase p at rows 14 and 15, columns 2p and 2p + 1. */

#define CLEAR 0x00000000u /* a cut-out texel: alpha 0, the sky shows */
#define PIC BLOCKTEX_SKY_PIC

_Static_assert(TILE_COUNT <= 12 * BLOCKTEX_PER_ROW + 14,
               "the tiles must end before the sun's block (row 12, column 14)");
_Static_assert(BLOCKTEX_PER_ROW == 16 && PIC == 2 * BLOCKTEX_TILE,
               "eight 2 x 2 moon blocks fill the last two rows of page 1");

int blocktex_sky_tile(int which)
{
    if (which > BLOCKTEX_SKY_SUN && which < BLOCKTEX_SKY_PICS)
        return 14 * BLOCKTEX_PER_ROW + 2 * (which - BLOCKTEX_SKY_MOON);
    return 12 * BLOCKTEX_PER_ROW + 14;
}

void blocktex_sky_uv(int which, float uv[4])
{
    blocktex_sub_uv(blocktex_sky_tile(which), 0, 0, PIC, PIC, uv);
}

/* The sun: a bright square core, a warm ring round it, an orange rim, and
 * short rays out of the middle of each side and each corner. */
uint32_t blocktex_sun32_texel(int x, int y)
{
    float dx = (float)x - 15.5f, dy = (float)y - 15.5f;
    float ax = fabsf(dx), ay = fabsf(dy), e = ax > ay ? ax : ay;
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 801), 5);

    if (e < 6.0f)
        return rgb(255, 252 + d / 2, 230 + d);
    if (e < 9.0f)
        return rgb(255, 238 + d, 160 + d);
    if (e < 11.0f)
        return rgb(255, 210 + d, 92 + d);
    if (e < 15.0f && (ax < 2.0f || ay < 2.0f || fabsf(ax - ay) < 1.0f))
        return rgb(255, 192 + d, 70 + d); /* the rays */
    return CLEAR;
}

/* The moon: a round blocky disc of radius 13 with craters. Phase p (0 full,
 * 4 new) lights the part a sphere lit from the side would show: the edge
 * between light and shadow is an ellipse k = cos(p * 45 degrees) of the way
 * across, the light on the right while waxing (p 5 to 7), on the left while
 * waning (p 1 to 3). The dark part is a faint grey-blue, so even the new
 * moon shows as a dim disc. */
uint32_t blocktex_moon32_texel(int phase, int x, int y)
{
    static const float k_craters[5][3] = {
        { -4.0f, -5.0f, 3.2f }, { 5.0f, -2.0f, 2.4f }, { -1.0f, 5.0f, 3.6f },
        { 6.0f, 6.0f, 1.6f }, { -7.0f, 2.0f, 1.8f },
    };
    const float r = 13.0f;
    float u = ((float)x - 15.5f) / r, v = ((float)y - 15.5f) / r, w, k, s;
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 802), 4), i;
    bool lit, rim = u * u + v * v > 0.80f;

    if (u * u + v * v > 1.0f)
        return CLEAR;
    phase = ((phase % 8) + 8) % 8;
    w = sqrtf(1.0f - v * v);
    k = cosf(0.78539816f * (float)phase);
    s = phase < 4 ? -1.0f : 1.0f;
    lit = phase == 0 || s * u > -k * w;
    if (!lit)
        return rim ? rgb(44 + d, 50 + d, 70 + d) : rgb(34 + d, 40 + d, 60 + d);
    for (i = 0; i < 5; i++) {
        float cx = (float)x - 15.5f - k_craters[i][0], cy = (float)y - 15.5f - k_craters[i][1];
        float c2 = cx * cx + cy * cy, rr = k_craters[i][2] * k_craters[i][2];

        if (c2 <= rr)
            return rgb(168 + d, 174 + d, 190 + d);
        if (c2 <= rr + 2.0f * k_craters[i][2] + 1.0f)
            return rgb(232 + d, 236 + d, 244 + d); /* the crater's bright rim */
    }
    return rim ? rgb(198 + d, 204 + d, 218 + d) : rgb(218 + d, 224 + d, 236 + d);
}

bool blocktex_sky_texel(int ax, int ay, uint32_t *out)
{
    int col = ax / BLOCKTEX_TILE, row = ay / BLOCKTEX_TILE;

    if (row == 14 || row == 15) {
        *out = blocktex_moon32_texel(col / 2, ax % PIC, ay % PIC);
        return true;
    }
    if (row >= 12 && row < 14 && col >= 14) {
        *out = blocktex_sun32_texel(ax % PIC, ay % PIC);
        return true;
    }
    return false;
}
