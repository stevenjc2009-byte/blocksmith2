#include "joinform.h"

#include <string.h>

#include "font.h"
#include "framebuffer.h"
#include "newworld.h"

/* Row 9-15: the JOIN SERVER screen's drawing and buttons (joinform.h),
 * in the new-world screen's look. */

#define TITLE_SCALE 3
#define TEXT_SCALE 2

static int on_box(int x, int y, int x0, int y0, int bw, int bh)
{
    return x >= x0 && x < x0 + bw && y >= y0 && y < y0 + bh;
}

bool joinform_list_button_at(int x, int y)
{
    return on_box(x, y, JOINFORM_LIST_X, JOINFORM_LIST_Y, JOINFORM_LIST_W, JOINFORM_LIST_H);
}

bool joinform_new_button_at(int x, int y)
{
    return on_box(x, y, JOINFORM_NEW_X, JOINFORM_NEW_Y, JOINFORM_NEW_W, JOINFORM_NEW_H);
}

JoinFormButton joinform_button_at(int x, int y, bool busy)
{
    if (on_box(x, y, NEWWORLD_BACK_X, NEWWORLD_BACK_Y, NEWWORLD_BACK_W, NEWWORLD_BACK_H))
        return JOINFORM_BACK;
    if (busy)
        return JOINFORM_NONE;
    if (on_box(x, y, NEWWORLD_BUTTON_X, JOINFORM_TYPE_Y, NEWWORLD_HALF_W, NEWWORLD_BUTTON_H))
        return JOINFORM_NAME;
    if (on_box(x, y, NEWWORLD_TYPE_X, JOINFORM_TYPE_Y, NEWWORLD_HALF_W, NEWWORLD_BUTTON_H))
        return JOINFORM_CODE;
    if (on_box(x, y, NEWWORLD_BUTTON_X, JOINFORM_JOIN_Y, NEWWORLD_BUTTON_W, NEWWORLD_BUTTON_H))
        return JOINFORM_JOIN;
    return JOINFORM_NONE;
}

static void rect(unsigned char *buf, int w, int h, int x0, int y0, int rw, int rh,
                 unsigned char r, unsigned char g, unsigned char b)
{
    int x, y;

    for (y = y0; y < y0 + rh; y++)
        for (x = x0; x < x0 + rw; x++)
            fb_put_bgr8(buf, w, h, x, y, r, g, b);
}

static void centred(unsigned char *buf, int w, int h, int x, int y, const char *text, int scale,
                    unsigned char r, unsigned char g, unsigned char b)
{
    font_draw_bgr8(buf, w, h, x - font_text_width(text, scale) / 2, y, text, scale, r, g, b);
}

/* A box, its words in white in the middle, scale big. */
static void box(unsigned char *buf, int w, int h, int x0, int y0, int bw, int bh, const char *text,
                int scale, unsigned char r, unsigned char g, unsigned char b)
{
    rect(buf, w, h, x0, y0, bw, bh, r, g, b);
    centred(buf, w, h, x0 + bw / 2, y0 + (bh - FONT_H * scale) / 2, text, scale, 255, 255, 255);
}

static void grey_box(unsigned char *buf, int w, int h, int x0, int y0, int bw, int bh,
                     const char *text, int scale)
{
    box(buf, w, h, x0, y0, bw, bh, text, scale, NEWWORLD_BUTTON_R, NEWWORLD_BUTTON_G,
        NEWWORLD_BUTTON_B);
}

void joinform_list_button_draw_bgr8(unsigned char *buf, int w, int h)
{
    grey_box(buf, w, h, JOINFORM_LIST_X, JOINFORM_LIST_Y, JOINFORM_LIST_W, JOINFORM_LIST_H, "JOIN",
             1);
}

void joinform_new_button_draw_bgr8(unsigned char *buf, int w, int h)
{
    grey_box(buf, w, h, JOINFORM_NEW_X, JOINFORM_NEW_Y, JOINFORM_NEW_W, JOINFORM_NEW_H,
             "LEFT  JOIN", 1);
}

/* A label in grey, then its value in gold (or "NONE YET" in grey). */
static void field(unsigned char *buf, int w, int h, int label_y, const char *label, int y,
                  const char *value)
{
    centred(buf, w, h, w / 2, label_y, label, TEXT_SCALE, NEWWORLD_GREY, NEWWORLD_GREY,
            NEWWORLD_GREY);
    if (value[0]) {
        /* a long host name: small, and its end if even that is too wide */
        int scale = font_text_width(value, TEXT_SCALE) <= w - 8 ? TEXT_SCALE : 1;
        int room = (w - 8) / (FONT_W + 1), n = (int)strlen(value);

        if (scale == 1 && n > room)
            value += n - room;
        centred(buf, w, h, w / 2, y + (scale == 1 ? 4 : 0), value, scale, SETTINGS_GOLD_R,
                SETTINGS_GOLD_G, SETTINGS_GOLD_B);
    } else
        centred(buf, w, h, w / 2, y, "NONE YET", TEXT_SCALE, 120, 120, 120);
}

void joinform_draw_bgr8(unsigned char *buf, int w, int h, const JoinForm *f, const char *note,
                        bool bad, bool busy)
{
    fb_fill_bgr8(buf, w * h, NEWWORLD_BG_R, NEWWORLD_BG_G, NEWWORLD_BG_B);
    grey_box(buf, w, h, NEWWORLD_BACK_X, NEWWORLD_BACK_Y, NEWWORLD_BACK_W, NEWWORLD_BACK_H,
             "B  BACK", TEXT_SCALE);
    centred(buf, w, h, w / 2, JOINFORM_TITLE_Y, "JOIN SERVER", TITLE_SCALE, 255, 255, 255);
    field(buf, w, h, JOINFORM_NAME_LABEL_Y, "NAME TAG", JOINFORM_NAME_Y, f->name);
    field(buf, w, h, JOINFORM_CODE_LABEL_Y, "SERVER CODE", JOINFORM_CODE_Y, f->code);
    if (!busy) {
        grey_box(buf, w, h, NEWWORLD_BUTTON_X, JOINFORM_TYPE_Y, NEWWORLD_HALF_W, NEWWORLD_BUTTON_H,
                 "Y  NAME", TEXT_SCALE);
        grey_box(buf, w, h, NEWWORLD_TYPE_X, JOINFORM_TYPE_Y, NEWWORLD_HALF_W, NEWWORLD_BUTTON_H,
                 "X  CODE", TEXT_SCALE);
        box(buf, w, h, NEWWORLD_BUTTON_X, JOINFORM_JOIN_Y, NEWWORLD_BUTTON_W, NEWWORLD_BUTTON_H,
            "A  JOIN", TEXT_SCALE, NEWWORLD_PLAY_R, NEWWORLD_PLAY_G, NEWWORLD_PLAY_B);
    }
    if (note && bad)
        centred(buf, w, h, w / 2, JOINFORM_NOTE_Y, note, TEXT_SCALE, 230, 80, 80);
    else if (note)
        centred(buf, w, h, w / 2, JOINFORM_NOTE_Y, note, TEXT_SCALE, SETTINGS_GOLD_R,
                SETTINGS_GOLD_G, SETTINGS_GOLD_B);
}

void joinform_ended_draw_bgr8(unsigned char *buf, int w, int h, const char *why)
{
    fb_fill_bgr8(buf, w * h, NEWWORLD_BG_R, NEWWORLD_BG_G, NEWWORLD_BG_B);
    centred(buf, w, h, w / 2, JOINFORM_TITLE_Y, "LEFT THE SERVER", TITLE_SCALE, 255, 255, 255);
    centred(buf, w, h, w / 2, JOINFORM_CODE_Y, why, TEXT_SCALE, SETTINGS_GOLD_R, SETTINGS_GOLD_G,
            SETTINGS_GOLD_B);
    box(buf, w, h, NEWWORLD_BUTTON_X, JOINFORM_JOIN_Y, NEWWORLD_BUTTON_W, NEWWORLD_BUTTON_H,
        "A  OK", TEXT_SCALE, NEWWORLD_PLAY_R, NEWWORLD_PLAY_G, NEWWORLD_PLAY_B);
}
