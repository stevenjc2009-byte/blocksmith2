#include "settings.h"

#include "font.h"
#include "framebuffer.h"

/* Drawing the settings screen and its controls page (settings.h). */

#define TEXT_SCALE 2
#define BOX_GREY 84 /* the arrow boxes */
#define NAME_GREY 200
#define HINT_GREY 150
#define ARROW_HALF 6 /* an arrow is 2 * HALF + 1 rows tall, HALF + 1 columns wide */

static const char *const NAMES[SETTINGS_ROWS] = {
    "VIEW DISTANCE", "MUSIC", "SOUNDS", "SHOW FPS", "LOOK SPEED", "INVERT LOOK", "CONTROLS",
};

/* The controls page: each button and what it does. */
static const char *const KEYS[][2] = {
    { "CIRCLE PAD", "WALK" },
    { "X B Y A", "LOOK" },
    { "C STICK", "LOOK" },
    { "R", "BREAK OR HIT" },
    { "L", "PLACE OR USE" },
    { "D-PAD DOWN", "SNEAK OR EXIT" },
    { "START", "SAVE AND QUIT" },
    { "SELECT", "SETTINGS" },
    { "TOUCH", "SCREEN BUTTONS" },
};
#define KEY_LINES ((int)(sizeof KEYS / sizeof KEYS[0]))

static void rect(unsigned char *buf, int w, int h, int x0, int y0, int rw, int rh,
                 unsigned char r, unsigned char g, unsigned char b)
{
    int x, y;

    for (y = y0; y < y0 + rh; y++)
        for (x = x0; x < x0 + rw; x++)
            fb_put_bgr8(buf, w, h, x, y, r, g, b);
}

/* text with its middle column at x. */
static void centred(unsigned char *buf, int w, int h, int x, int y, const char *text,
                    unsigned char r, unsigned char g, unsigned char b)
{
    font_draw_bgr8(buf, w, h, x - font_text_width(text, TEXT_SCALE) / 2, y, text, TEXT_SCALE, r,
                   g, b);
}

/* An arrow in the box whose left edge is x0, on a row whose top is y0,
 * pointing left (dir -1) or right (1). */
static void arrow(unsigned char *buf, int w, int h, int x0, int y0, int dir)
{
    int mid = y0 + SETTINGS_ROW_H / 2 - 1;
    int tip = x0 + SETTINGS_ARROW_W / 2 + (dir < 0 ? -ARROW_HALF / 2 : ARROW_HALF / 2);
    int i;

    rect(buf, w, h, x0 + 2, y0 + 2, SETTINGS_ARROW_W - 4, SETTINGS_ROW_H - 4, BOX_GREY, BOX_GREY,
         BOX_GREY);
    for (i = 0; i <= ARROW_HALF; i++) /* a column a step back from the tip, i rows each way */
        rect(buf, w, h, tip - dir * i, mid - i, 1, 2 * i + 1, 255, 255, 255);
}

static void list(unsigned char *buf, int w, int h, const Settings *s)
{
    char text[8];
    int r;

    centred(buf, w, h, w / 2, SETTINGS_TITLE_Y, "SETTINGS", 255, 255, 255);
    for (r = 0; r < SETTINGS_ROWS; r++) {
        int y0 = SETTINGS_ROW_Y0 + r * SETTINGS_ROW_H;
        int ty = y0 + (SETTINGS_ROW_H - FONT_H * TEXT_SCALE) / 2;
        bool chosen = r == s->row;

        if (chosen) {
            rect(buf, w, h, 0, y0, w, SETTINGS_ROW_H, SETTINGS_ROW_R, SETTINGS_ROW_G,
                 SETTINGS_ROW_B);
            font_draw_bgr8(buf, w, h, SETTINGS_LABEL_X, ty, NAMES[r], TEXT_SCALE, SETTINGS_GOLD_R,
                           SETTINGS_GOLD_G, SETTINGS_GOLD_B);
        } else {
            font_draw_bgr8(buf, w, h, SETTINGS_LABEL_X, ty, NAMES[r], TEXT_SCALE, NAME_GREY,
                           NAME_GREY, NAME_GREY);
        }
        if (r != SETTINGS_CONTROLS) {
            arrow(buf, w, h, SETTINGS_LESS_X, y0, -1);
            arrow(buf, w, h, SETTINGS_MORE_X, y0, 1);
        }
        settings_value_text(s, r, text);
        if (chosen)
            centred(buf, w, h, SETTINGS_VALUE_X, ty, text, SETTINGS_GOLD_R, SETTINGS_GOLD_G,
                    SETTINGS_GOLD_B);
        else
            centred(buf, w, h, SETTINGS_VALUE_X, ty, text, 255, 255, 255);
    }
    centred(buf, w, h, w / 2, SETTINGS_HINT_Y, "SELECT TO CLOSE", HINT_GREY, HINT_GREY,
            HINT_GREY);
}

static void controls(unsigned char *buf, int w, int h)
{
    int i;

    centred(buf, w, h, w / 2, SETTINGS_TITLE_Y, "CONTROLS", 255, 255, 255);
    for (i = 0; i < KEY_LINES; i++) {
        int y = SETTINGS_KEY_Y0 + i * SETTINGS_KEY_H;

        font_draw_bgr8(buf, w, h, SETTINGS_LABEL_X, y, KEYS[i][0], TEXT_SCALE, SETTINGS_GOLD_R,
                       SETTINGS_GOLD_G, SETTINGS_GOLD_B);
        font_draw_bgr8(buf, w, h, SETTINGS_KEY_ACTION_X, y, KEYS[i][1], TEXT_SCALE, 255, 255, 255);
    }
    centred(buf, w, h, w / 2, SETTINGS_HINT_Y, "B OR TOUCH TO GO BACK", HINT_GREY, HINT_GREY,
            HINT_GREY);
}

void settings_draw_bgr8(unsigned char *buf, int w, int h, const Settings *s)
{
    fb_fill_bgr8(buf, w * h, SETTINGS_BG_R, SETTINGS_BG_G, SETTINGS_BG_B);
    if (s->controls)
        controls(buf, w, h);
    else
        list(buf, w, h, s);
}
