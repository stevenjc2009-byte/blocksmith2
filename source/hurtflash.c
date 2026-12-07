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
    float flash = f->left > 0.0f ? f->left / HURTFLASH_S : 0.0f;

    if (f->last > 0 && f->last <= HURTFLASH_LOW_HALVES && flash < HURTFLASH_LOW_LEVEL)
        return HURTFLASH_LOW_LEVEL; /* low health: the steady edge */
    return flash;
}

/* The way in from the nearest edge, 0 at it, along an axis of n pixels. */
static int from_edge(int v, int n)
{
    return v < n - 1 - v ? v : n - 1 - v;
}

/* One pixel mixed a / 256 of the way to red (shifts only: the 3DS has no
 * divide instruction, and this runs over thousands of pixels). */
static void redden(unsigned char *p, int a)
{
    p[0] = (unsigned char)(p[0] * (256 - a) >> 8);                /* blue down */
    p[1] = (unsigned char)(p[1] * (256 - a) >> 8);                /* green down */
    p[2] = (unsigned char)((p[2] * (256 - a) + 210 * a) >> 8);    /* red towards 210 */
}

void hurtflash_draw_bgr8(unsigned char *buf, int w, int h, float level)
{
    int l256 = (int)(level * 256.0f + 0.5f), mix[HURTFLASH_BAND], d, x, y;

    if (l256 <= 0 || w < 2 * HURTFLASH_BAND || h < 2 * HURTFLASH_BAND)
        return;
    if (l256 > 256)
        l256 = 256;
    for (d = 0; d < HURTFLASH_BAND; d++) { /* strongest at the very edge, none at the band's inside */
        int way = HURTFLASH_BAND - d;

        mix[d] = l256 * (HURTFLASH_EDGE_PCT * 256 / 100) / 256 * (way * way) / (HURTFLASH_BAND * HURTFLASH_BAND);
    }
    for (x = 0; x < w; x++) {
        unsigned char *col = buf + x * h * 3;
        int dx = from_edge(x, w);

        if (dx < HURTFLASH_BAND) /* the left and right bands: whole columns */
            for (y = 0; y < h; y++) {
                int dy = from_edge(y, h);

                redden(col + y * 3, mix[dy < dx ? dy : dx]);
            }
        else /* between them: the top and bottom bands only */
            for (d = 0; d < HURTFLASH_BAND; d++) {
                redden(col + d * 3, mix[d]);
                redden(col + (h - 1 - d) * 3, mix[d]);
            }
    }
}
