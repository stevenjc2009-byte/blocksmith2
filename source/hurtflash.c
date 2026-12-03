#include "hurtflash.h"

/* LIGHT-19 (hurtflash.h). */

void hurtflash_step(HurtFlash *f, int health, float dt)
{
    if (health < f->last)
        f->left = HURTFLASH_S;
    else if (f->left > 0.0f)
        f->left = f->left > dt ? f->left - dt : 0.0f;
    f->last = health;
}

float hurtflash_level(const HurtFlash *f)
{
    return f->left > 0.0f ? f->left / HURTFLASH_S : 0.0f;
}

/* The red mixed in at (x, y), 0 .. 256ths: 12% in the middle, rising with
 * the square of the way to the edge (the larger of the two axes' ways). */
static int mix256(int x, int y, int w, int h, int level256)
{
    int ex = x * 2 - (w - 1), ey = y * 2 - (h - 1), e, e2;

    ex = ex < 0 ? -ex : ex;
    ey = ey < 0 ? -ey : ey;
    /* the way out in 0 .. 256, scaled by each axis so a corner is 256 */
    ex = ex * 256 / (w - 1);
    ey = ey * 256 / (h - 1);
    e = ex > ey ? ex : ey;
    e2 = e * e / 256; /* 0 .. 256 */
    return level256 * (31 + (HURTFLASH_EDGE_PCT * 256 / 100 - 31) * e2 / 256) / 256;
}

void hurtflash_draw_bgr8(unsigned char *buf, int w, int h, float level)
{
    int l256 = (int)(level * 256.0f + 0.5f), x, y;

    if (l256 <= 0 || w < 2 || h < 2)
        return;
    if (l256 > 256)
        l256 = 256;
    for (x = 0; x < w; x++)
        for (y = 0; y < h; y++) {
            unsigned char *p = buf + (x * h + (h - 1 - y)) * 3;
            int a = mix256(x, y, w, h, l256);

            p[0] = (unsigned char)(p[0] * (256 - a) / 256);                /* blue down */
            p[1] = (unsigned char)(p[1] * (256 - a) / 256);                /* green down */
            p[2] = (unsigned char)((p[2] * (256 - a) + 210 * a) / 256);    /* red towards 210 */
        }
}
