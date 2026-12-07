#include "achieve_draw.h"

#include <string.h>

#include "font.h"
#include "framebuffer.h"
#include "settings.h"

/* Drawing the achievements' page and banner (achieve_draw.h, row 7-07). */

#define BIG 2 /* the title, the hint and the banner: twice the font's size */
#define HINT_GREY 150
#define TITLE_TEXT 32 /* "ACHIEVEMENTS 18 OF 18", with its end */

static void rect(unsigned char *buf, int w, int h, int x0, int y0, int rw, int rh,
                 unsigned char r, unsigned char g, unsigned char b)
{
    int x, y;

    for (y = y0; y < y0 + rh; y++)
        for (x = x0; x < x0 + rw; x++)
            fb_put_bgr8(buf, w, h, x, y, r, g, b);
}

/* text twice the font's size, its middle column at x. */
static void centred(unsigned char *buf, int w, int h, int x, int y, const char *text,
                    unsigned char r, unsigned char g, unsigned char b)
{
    font_draw_bgr8(buf, w, h, x - font_text_width(text, BIG) / 2, y, text, BIG, r, g, b);
}

/* Goal g's row (the slot'th on its page): bright if earned, dim if not. */
static void row(unsigned char *buf, int w, int h, const Achieve *a, int g, int slot)
{
    int y0 = ACHIEVE_PAGE_Y0 + slot * ACHIEVE_PAGE_H, ty = y0 + 1;

    if (achieve_has(a, g)) {
        rect(buf, w, h, ACHIEVE_MARK_X, ty + 1, ACHIEVE_MARK, ACHIEVE_MARK, SETTINGS_GOLD_R,
             SETTINGS_GOLD_G, SETTINGS_GOLD_B);
        font_draw_bgr8(buf, w, h, ACHIEVE_NAME_X, ty, achieve_name(g), 1, SETTINGS_GOLD_R,
                       SETTINGS_GOLD_G, SETTINGS_GOLD_B);
        font_draw_bgr8(buf, w, h, ACHIEVE_HOW_X, ty, achieve_how(g), 1, 255, 255, 255);
    } else {
        font_draw_bgr8(buf, w, h, ACHIEVE_NAME_X, ty, achieve_name(g), 1, ACHIEVE_DIM,
                       ACHIEVE_DIM, ACHIEVE_DIM);
        font_draw_bgr8(buf, w, h, ACHIEVE_HOW_X, ty, achieve_how(g), 1, ACHIEVE_DIM, ACHIEVE_DIM,
                       ACHIEVE_DIM);
    }
}

void achieve_page_draw_bgr8(unsigned char *buf, int w, int h, const Achieve *a, bool more)
{
    char title[TITLE_TEXT] = "ACHIEVEMENTS", count[ACHIEVE_TEXT];
    int g;

    if (a == NULL) {
        centred(buf, w, h, w / 2, SETTINGS_TITLE_Y, title, 255, 255, 255);
        centred(buf, w, h, w / 2, SETTINGS_STATS_NONE_Y, "NO WORLD OPEN", 255, 255, 255);
    } else {
        achieve_count_text(a, count);
        strcat(title, " ");
        strcat(title, count);
        centred(buf, w, h, w / 2, SETTINGS_TITLE_Y, title, 255, 255, 255);
        for (g = more ? ACHIEVE_PER_PAGE : 0; g < ACHIEVE_COUNT && g < (more ? 2 : 1) * ACHIEVE_PER_PAGE; g++)
            row(buf, w, h, a, g, g - (more ? ACHIEVE_PER_PAGE : 0));
        if (!a->on)
            font_draw_bgr8(buf, w, h, w / 2 - font_text_width("CREATIVE WORLDS EARN NONE", 1) / 2,
                           ACHIEVE_NOTE_Y, "CREATIVE WORLDS EARN NONE", 1, HINT_GREY, HINT_GREY,
                           HINT_GREY);
    }
    centred(buf, w, h, w / 2, SETTINGS_HINT_Y, more ? "R STATS  B BACK" : "R MORE  B BACK", HINT_GREY,
            HINT_GREY, HINT_GREY);
}

void achieve_banner_draw_bgr8(unsigned char *buf, int w, int h, const Achieve *a)
{
    const char *name;
    int tw, bw, bh, x0, line = FONT_H * BIG;

    if (a->banner == ACHIEVE_NONE)
        return;
    name = achieve_name(a->banner);
    tw = font_text_width(name, BIG);
    if (tw < font_text_width("ACHIEVEMENT", BIG))
        tw = font_text_width("ACHIEVEMENT", BIG);
    bw = tw + 2 * ACHIEVE_BANNER_PAD;
    bh = 2 * line + ACHIEVE_BANNER_GAP + 2 * ACHIEVE_BANNER_PAD;
    x0 = (w - bw) / 2;
    rect(buf, w, h, x0, ACHIEVE_BANNER_Y, bw, bh, SETTINGS_GOLD_R, SETTINGS_GOLD_G,
         SETTINGS_GOLD_B); /* a gold edge round it */
    rect(buf, w, h, x0 + 1, ACHIEVE_BANNER_Y + 1, bw - 2, bh - 2, SETTINGS_BG_R, SETTINGS_BG_G,
         SETTINGS_BG_B);
    centred(buf, w, h, w / 2, ACHIEVE_BANNER_Y + ACHIEVE_BANNER_PAD, "ACHIEVEMENT",
            SETTINGS_GOLD_R, SETTINGS_GOLD_G, SETTINGS_GOLD_B);
    centred(buf, w, h, w / 2, ACHIEVE_BANNER_Y + ACHIEVE_BANNER_PAD + line + ACHIEVE_BANNER_GAP,
            name, 255, 255, 255);
}
