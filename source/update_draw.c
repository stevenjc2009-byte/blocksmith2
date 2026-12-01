#include "update_draw.h"

#include "font.h"
#include "framebuffer.h"
#include "newworld.h"
#include "settings.h"
#include "worldlist.h"

/* Drawing the update screen and the title screen's hint (update_draw.h). */

#define TITLE_SCALE 3
#define TEXT_SCALE 2
#define GREY 200
#define FAIL_R 255 /* the save message's red (saveui.h) */
#define FAIL_G 110
#define FAIL_B 90
#define TEXT_MAX 64

/* The two letters the font lacks, as font.c keeps its own. */
static const unsigned char k_dot[FONT_H] = { 0x00, 0x00, 0x00, 0x00, 0x00, 0x0C, 0x0C };
static const unsigned char k_percent[FONT_H] = { 0x19, 0x1A, 0x02, 0x04, 0x08, 0x0B, 0x13 };

static void rect(unsigned char *buf, int w, int h, int x0, int y0, int rw, int rh,
                 unsigned char r, unsigned char g, unsigned char b)
{
    int x, y;

    for (y = y0; y < y0 + rh; y++)
        for (x = x0; x < x0 + rw; x++)
            fb_put_bgr8(buf, w, h, x, y, r, g, b);
}

static void rows(unsigned char *buf, int w, int h, int x, int y, const unsigned char *row,
                 int scale, unsigned char r, unsigned char g, unsigned char b)
{
    int i, j;

    for (j = 0; j < FONT_H; j++)
        for (i = 0; i < FONT_W; i++)
            if (row[j] & (0x10 >> i))
                rect(buf, w, h, x + i * scale, y + j * scale, scale, scale, r, g, b);
}

void upd_text_draw_bgr8(unsigned char *buf, int w, int h, int x, int y, const char *text,
                        int scale, unsigned char r, unsigned char g, unsigned char b)
{
    for (; *text != '\0'; text++, x += (FONT_W + 1) * scale) {
        char one[2] = { *text, '\0' };

        if (*text == '.')
            rows(buf, w, h, x, y, k_dot, scale, r, g, b);
        else if (*text == '%')
            rows(buf, w, h, x, y, k_percent, scale, r, g, b);
        else
            font_draw_bgr8(buf, w, h, x, y, one, scale, r, g, b);
    }
}

static void centred(unsigned char *buf, int w, int h, int y, const char *text, int scale,
                    unsigned char r, unsigned char g, unsigned char b)
{
    upd_text_draw_bgr8(buf, w, h, (w - font_text_width(text, scale)) / 2, y, text, scale, r, g,
                       b);
}

/* A button at (left, top), its words in white in the middle, as the
 * world list draws its own. */
static void button(unsigned char *buf, int w, int h, int left, int top, const char *text,
                   unsigned char r, unsigned char g, unsigned char b)
{
    rect(buf, w, h, left, top, WORLDLIST_BUTTON_W, WORLDLIST_BUTTON_H, r, g, b);
    upd_text_draw_bgr8(buf, w, h,
                       left + (WORLDLIST_BUTTON_W - font_text_width(text, TEXT_SCALE)) / 2,
                       top + (WORLDLIST_BUTTON_H - FONT_H * TEXT_SCALE) / 2, text, TEXT_SCALE,
                       255, 255, 255);
}

void upd_draw_bgr8(unsigned char *buf, int w, int h, const Update *u)
{
    char text[TEXT_MAX];
    const char *left = upd_left_button(u), *right = upd_right_button(u);
    bool gold = u->state == UPD_FOUND || u->state == UPD_INSTALLED;
    bool failed = u->state == UPD_CHECK_FAILED || u->state == UPD_INSTALL_FAILED;

    fb_fill_bgr8(buf, w * h, SETTINGS_BG_R, SETTINGS_BG_G, SETTINGS_BG_B);
    centred(buf, w, h, UPD_TITLE_Y, "GAME UPDATE", TITLE_SCALE, 255, 255, 255);
    upd_line(u, text, sizeof text);
    if (gold)
        centred(buf, w, h, UPD_LINE_Y, text, TEXT_SCALE, SETTINGS_GOLD_R, SETTINGS_GOLD_G,
                SETTINGS_GOLD_B);
    else if (failed)
        centred(buf, w, h, UPD_LINE_Y, text, TEXT_SCALE, FAIL_R, FAIL_G, FAIL_B);
    else
        centred(buf, w, h, UPD_LINE_Y, text, TEXT_SCALE, 255, 255, 255);
    upd_detail(u, text, sizeof text);
    centred(buf, w, h, UPD_DETAIL_Y, text, TEXT_SCALE, GREY, GREY, GREY);
    if (u->state == UPD_INSTALLING) {
        int fill = upd_bar_fill(u->done, u->total, UPD_BAR_W);

        rect(buf, w, h, UPD_BAR_X, UPD_BAR_Y, UPD_BAR_W, UPD_BAR_H, UPD_BAR_R, UPD_BAR_G,
             UPD_BAR_B);
        rect(buf, w, h, UPD_BAR_X, UPD_BAR_Y, fill, UPD_BAR_H, NEWWORLD_PLAY_R, NEWWORLD_PLAY_G,
             NEWWORLD_PLAY_B);
    }
    if (left != NULL)
        button(buf, w, h, WORLDLIST_LEFT_X, WORLDLIST_TOP_Y, left, NEWWORLD_PLAY_R,
               NEWWORLD_PLAY_G, NEWWORLD_PLAY_B);
    if (right != NULL)
        button(buf, w, h, WORLDLIST_RIGHT_X, WORLDLIST_TOP_Y, right, NEWWORLD_BUTTON_R,
               NEWWORLD_BUTTON_G, NEWWORLD_BUTTON_B);
}

/* text with a dark copy behind it, as the title's name is drawn. */
static void shadowed(unsigned char *buf, int w, int h, int x, int y, const char *text)
{
    upd_text_draw_bgr8(buf, w, h, x + 1, y + 1, text, TEXT_SCALE, 30, 30, 30);
    upd_text_draw_bgr8(buf, w, h, x, y, text, TEXT_SCALE, 255, 255, 255);
}

void upd_hint_draw_bgr8(unsigned char *buf, int w, int h)
{
    UpdVersion game;
    char v[UPD_VERSION_TEXT];

    upd_version_game(&game);
    upd_version_text(&game, v, sizeof v);
    shadowed(buf, w, h, UPD_HINT_INSET, UPD_HINT_Y, v);
    shadowed(buf, w, h, w - UPD_HINT_INSET - font_text_width(UPD_HINT, TEXT_SCALE), UPD_HINT_Y,
             UPD_HINT);
}
