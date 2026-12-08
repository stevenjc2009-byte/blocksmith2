#include "dim_banner.h"

#include "dim.h"
#include "font.h"
#include "framebuffer.h"
#include "settings.h"

/* DIM-18: the dimension's name on arrival (dim_banner.h). */

#define BIG 2

static DimBanner s_live = { DIM_HOME, 0, -1, 0 };

void dim_banner_init(DimBanner *b)
{
    b->seen = DIM_HOME;
    b->left = 0;
    b->clue = -1;
    b->clue_left = 0;
}

bool dim_banner_see(DimBanner *b, int dim)
{
    if (dim == b->seen || !dim_ok(dim))
        return false;
    b->seen = dim;
    b->left = DIM_BANNER_FRAMES;
    b->clue = -1; /* DIM-12: the last place's clue is no use here */
    b->clue_left = 0;
    return true;
}

void dim_banner_clue(DimBanner *b, int dim)
{
    if (!dim_ok(dim) || dim_info(dim)->clue == NULL)
        return;
    b->clue = dim;
    b->clue_left = DIM_BANNER_CLUE_FRAMES;
}

void dim_banner_tick(DimBanner *b)
{
    if (b->left > 0)
        b->left--;
    else if (b->clue_left > 0)
        b->clue_left--;
}

bool dim_banner_on(const DimBanner *b)
{
    return b->left > 0 || b->clue_left > 0;
}

void dim_banner_text(int dim, char out[DIM_BANNER_TEXT])
{
    const char *s = dim_info(dim)->name;
    int i;

    for (i = 0; s[i] && i < DIM_BANNER_TEXT - 1; i++)
        out[i] = s[i] >= 'a' && s[i] <= 'z' ? (char)(s[i] - 'a' + 'A') : s[i];
    out[i] = '\0';
}

static void rect(unsigned char *buf, int w, int h, int x0, int y0, int rw, int rh, unsigned char r,
                 unsigned char g, unsigned char bl)
{
    int x, y;

    for (y = y0; y < y0 + rh; y++)
        for (x = x0; x < x0 + rw; x++)
            fb_put_bgr8(buf, w, h, x, y, r, g, bl);
}

void dim_banner_draw_bgr8(unsigned char *buf, int w, int h, const DimBanner *b)
{
    char name[DIM_BANNER_TEXT];
    const DimInfo *d = dim_info(b->seen);
    const char *text = name;
    int tw, bw, bh, x0, big = BIG;
    unsigned char r = SETTINGS_BG_R, g = SETTINGS_BG_G, bl = SETTINGS_BG_B;

    if (!dim_banner_on(b))
        return;
    dim_banner_text(b->seen, name);
    if (b->left == 0) { /* DIM-12: the clue, small, in the same box */
        text = dim_info(b->clue)->clue;
        big = 1;
    }
    if (!d->day) { /* filled with its haze's colour */
        r = (unsigned char)(d->clear >> 24);
        g = (unsigned char)(d->clear >> 16);
        bl = (unsigned char)(d->clear >> 8);
    }
    tw = font_text_width(text, big);
    bw = tw + 2 * DIM_BANNER_PAD;
    bh = FONT_H * big + 2 * DIM_BANNER_PAD;
    x0 = (w - bw) / 2;
    rect(buf, w, h, x0, DIM_BANNER_Y, bw, bh, SETTINGS_GOLD_R, SETTINGS_GOLD_G, SETTINGS_GOLD_B);
    rect(buf, w, h, x0 + 1, DIM_BANNER_Y + 1, bw - 2, bh - 2, r, g, bl);
    font_draw_bgr8(buf, w, h, x0 + DIM_BANNER_PAD, DIM_BANNER_Y + DIM_BANNER_PAD, text, big, 255, 255, 255);
}

DimBanner *dim_banner_live(void)
{
    return &s_live;
}
