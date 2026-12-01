#include "photo.h"

#include "font.h"
#include "framebuffer.h"
#include "settings.h"

/* Photo mode's bottom screen and the settings list's PHOTO box (photo.h,
 * row 7-11), in the settings screen's colours. */

#define SCALE 2
#define BOX_GREY 84
#define NAME_GREY 200
#define HINT_LINES 7

static void rect(unsigned char *buf, int w, int h, int x0, int y0, int rw, int rh,
                 unsigned char r, unsigned char g, unsigned char b)
{
    int x, y;

    for (y = y0; y < y0 + rh; y++)
        for (x = x0; x < x0 + rw; x++)
            fb_put_bgr8(buf, w, h, x, y, r, g, b);
}

/* text at scale, its middle column at x. */
static void centred(unsigned char *buf, int w, int h, int x, int y, const char *text, int scale,
                    unsigned char r, unsigned char g, unsigned char b)
{
    font_draw_bgr8(buf, w, h, x - font_text_width(text, scale) / 2, y, text, scale, r, g, b);
}

/* What each line does, and its button (the look keys and pad never move;
 * the rest are as the controls page has them, keymap.h). */
static const char *const DOES[HINT_LINES] = {
    "FLY", "TURN", "RISE", "SINK", "TAKE PHOTO", "FREEZE TIME", "BACK",
};

static const char *hint_key(const KeyMap *keys, int line)
{
    static const int ACTION[HINT_LINES] = { -1, -1, KEYMAP_CAMERA, KEYMAP_SNEAK, KEYMAP_BREAK,
                                            KEYMAP_PLACE, -1 };

    if (line == 0)
        return "CIRCLE PAD";
    if (line == 1)
        return "LOOK KEYS";
    if (line == HINT_LINES - 1)
        return "SELECT";
    return keymap_button_name(keys->button[ACTION[line]]);
}

static void box(unsigned char *buf, int w, int h, int b, const char *text, bool lit)
{
    int x0 = PHOTO_BTN_X0 + b * (PHOTO_BTN_W + PHOTO_BTN_GAP);

    if (lit) {
        rect(buf, w, h, x0, PHOTO_BTN_Y, PHOTO_BTN_W, PHOTO_BTN_H, SETTINGS_GOLD_R,
             SETTINGS_GOLD_G, SETTINGS_GOLD_B);
        centred(buf, w, h, x0 + PHOTO_BTN_W / 2, PHOTO_BTN_Y + (PHOTO_BTN_H - FONT_H * SCALE) / 2,
                text, SCALE, SETTINGS_BG_R, SETTINGS_BG_G, SETTINGS_BG_B);
        return;
    }
    rect(buf, w, h, x0, PHOTO_BTN_Y, PHOTO_BTN_W, PHOTO_BTN_H, BOX_GREY, BOX_GREY, BOX_GREY);
    centred(buf, w, h, x0 + PHOTO_BTN_W / 2, PHOTO_BTN_Y + (PHOTO_BTN_H - FONT_H * SCALE) / 2,
            text, SCALE, 255, 255, 255);
}

void photo_draw_bgr8(unsigned char *buf, int w, int h, const Photo *p, const KeyMap *keys)
{
    char text[PHOTO_TEXT];
    int i;

    fb_fill_bgr8(buf, w * h, SETTINGS_BG_R, SETTINGS_BG_G, SETTINGS_BG_B);
    centred(buf, w, h, w / 2, PHOTO_TITLE_Y, "PHOTO MODE", SCALE, 255, 255, 255);
    for (i = 0; i < HINT_LINES; i++) {
        int y = PHOTO_HINT_Y0 + i * PHOTO_HINT_H;

        font_draw_bgr8(buf, w, h, SETTINGS_LABEL_X, y, DOES[i], SCALE, NAME_GREY, NAME_GREY,
                       NAME_GREY);
        font_draw_bgr8(buf, w, h, PHOTO_KEY_X, y, hint_key(keys, i), SCALE, 255, 255, 255);
    }
    photo_msg_text(p, text);
    centred(buf, w, h, w / 2, PHOTO_MSG_Y, text, SCALE, SETTINGS_GOLD_R, SETTINGS_GOLD_G,
            SETTINGS_GOLD_B);
    box(buf, w, h, PHOTO_BTN_SHOOT, "PHOTO", false);
    box(buf, w, h, PHOTO_BTN_FREEZE, p->frozen ? "FROZEN" : "FREEZE", p->frozen);
    box(buf, w, h, PHOTO_BTN_EXIT, "EXIT", false);
}

void photo_tab_draw_bgr8(unsigned char *buf, int w, int h)
{
    rect(buf, w, h, PHOTO_TAB_X, PHOTO_TAB_Y, PHOTO_TAB_W, PHOTO_TAB_H, BOX_GREY, BOX_GREY,
         BOX_GREY);
    centred(buf, w, h, PHOTO_TAB_X + PHOTO_TAB_W / 2, PHOTO_TAB_Y + (PHOTO_TAB_H - FONT_H) / 2,
            "Y PHOTO", 1, 255, 255, 255);
}
