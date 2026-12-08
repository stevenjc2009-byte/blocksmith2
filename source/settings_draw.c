#include "settings.h"

#include "achieve_draw.h"
#include "font.h"
#include "framebuffer.h"

/* Drawing the settings screen and its controls, stats and textures pages
 * (settings.h). */

#define TEXT_SCALE 2
#define BOX_GREY 84 /* the arrow boxes */
#define NAME_GREY 200
#define HINT_GREY 150
#define OFF_GREY 110 /* row 7-13: NEW 3DS SPEED on an old 3DS, which cannot change it */
#define ARROW_HALF 5 /* an arrow is 2 * HALF + 1 rows tall, HALF + 1 columns wide (OPT-3: 15-high rows) */

static const char *const NAMES[SETTINGS_ROWS] = {
    "VIEW DISTANCE", "MUSIC", "SOUNDS", "SHOW FPS", "LOOK SPEED", "INVERT LOOK", "NEW 3DS SPEED",
    "OVERLAP", "CONTROLS", "STATS", "TEXTURES", "CHARACTER",
};

/* The controls page's line of the buttons that never move (row 7-03). */
#define FIXED_TEXT "PAD WALK  C STICK LOOK  START QUIT  SELECT MENU"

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
    int mid = y0 + (SETTINGS_ROW_H - 1) / 2; /* the box's middle row */
    int tip = x0 + SETTINGS_ARROW_W / 2 + (dir < 0 ? -ARROW_HALF / 2 : ARROW_HALF / 2);
    int i;

    rect(buf, w, h, x0 + 2, y0 + 2, SETTINGS_ARROW_W - 4, SETTINGS_ROW_H - 4, BOX_GREY, BOX_GREY,
         BOX_GREY);
    for (i = 0; i <= ARROW_HALF; i++) /* a column a step back from the tip, i rows each way */
        rect(buf, w, h, tip - dir * i, mid - i, 1, 2 * i + 1, 255, 255, 255);
}

static void list(unsigned char *buf, int w, int h, const Settings *s)
{
    char text[SETTINGS_TEXT];
    int r;

    centred(buf, w, h, w / 2, SETTINGS_TITLE_Y, "SETTINGS", 255, 255, 255);
    photo_tab_draw_bgr8(buf, w, h); /* row 7-11 */
    rect(buf, w, h, SETTINGS_MORE_TAB_X, SETTINGS_MORE_TAB_Y, SETTINGS_MORE_TAB_W, SETTINGS_MORE_TAB_H,
         BOX_GREY, BOX_GREY, BOX_GREY); /* v0.4.0: the MORE SETTINGS page's tab */
    font_draw_bgr8(buf, w, h, SETTINGS_MORE_TAB_X + (SETTINGS_MORE_TAB_W - font_text_width("R MORE", 1)) / 2,
                   SETTINGS_MORE_TAB_Y + (SETTINGS_MORE_TAB_H - FONT_H) / 2, "R MORE", 1, 255, 255, 255);
    for (r = 0; r < SETTINGS_ROWS; r++) {
        int y0 = SETTINGS_ROW_Y0 + r * SETTINGS_ROW_H;
        int ty = y0 + (SETTINGS_ROW_H - FONT_H * TEXT_SCALE) / 2;
        bool chosen = r == s->row;
        bool off = r == SETTINGS_SPEED && !s->new3ds; /* row 7-13: greyed, no arrows */

        if (chosen)
            rect(buf, w, h, 0, y0, w, SETTINGS_ROW_H, SETTINGS_ROW_R, SETTINGS_ROW_G,
                 SETTINGS_ROW_B);
        settings_value_text(s, r, text);
        if (off) {
            font_draw_bgr8(buf, w, h, SETTINGS_LABEL_X, ty, NAMES[r], TEXT_SCALE, OFF_GREY,
                           OFF_GREY, OFF_GREY);
            centred(buf, w, h, SETTINGS_VALUE_X, ty, text, OFF_GREY, OFF_GREY, OFF_GREY);
            continue;
        }
        if (chosen) {
            font_draw_bgr8(buf, w, h, SETTINGS_LABEL_X, ty, NAMES[r], TEXT_SCALE, SETTINGS_GOLD_R,
                           SETTINGS_GOLD_G, SETTINGS_GOLD_B);
        } else {
            font_draw_bgr8(buf, w, h, SETTINGS_LABEL_X, ty, NAMES[r], TEXT_SCALE, NAME_GREY,
                           NAME_GREY, NAME_GREY);
        }
        if (r < SETTINGS_CONTROLS) { /* CONTROLS, STATS and TEXTURES open a page */
            arrow(buf, w, h, SETTINGS_LESS_X, y0, -1);
            arrow(buf, w, h, SETTINGS_MORE_X, y0, 1);
        }
        if (chosen)
            centred(buf, w, h, SETTINGS_VALUE_X, ty, text, SETTINGS_GOLD_R, SETTINGS_GOLD_G,
                    SETTINGS_GOLD_B);
        else
            centred(buf, w, h, SETTINGS_VALUE_X, ty, text, 255, 255, 255);
    }
    centred(buf, w, h, w / 2, SETTINGS_HINT_Y, "SELECT TO CLOSE", HINT_GREY, HINT_GREY,
            HINT_GREY);
}

/* Each action and its button, the chosen row in gold on its band. */
static void controls(unsigned char *buf, int w, int h, const Settings *s)
{
    int r;

    centred(buf, w, h, w / 2, SETTINGS_TITLE_Y, "CONTROLS", 255, 255, 255);
    for (r = 0; r < SETTINGS_KEY_ROWS; r++) {
        int y0 = SETTINGS_KEY_Y0 + r * SETTINGS_KEY_H;
        int ty = y0 + (SETTINGS_KEY_H - FONT_H * TEXT_SCALE) / 2;
        bool chosen = r == s->key_row;
        bool reset = r == SETTINGS_KEY_RESET;
        const char *name = reset ? "RESET ALL" : keymap_action_name(r);
        const char *button = reset              ? ""
                             : chosen && s->waiting ? "PRESS ONE"
                                                    : keymap_button_name(s->keys.button[r]);
        unsigned char nr = NAME_GREY, ng = NAME_GREY, nb = NAME_GREY;
        unsigned char br = 255, bg = 255, bb = 255;

        if (chosen) {
            rect(buf, w, h, 0, y0, w, SETTINGS_KEY_H, SETTINGS_ROW_R, SETTINGS_ROW_G,
                 SETTINGS_ROW_B);
            nr = br = SETTINGS_GOLD_R;
            ng = bg = SETTINGS_GOLD_G;
            nb = bb = SETTINGS_GOLD_B;
        }
        font_draw_bgr8(buf, w, h, SETTINGS_LABEL_X, ty, name, TEXT_SCALE, nr, ng, nb);
        font_draw_bgr8(buf, w, h, SETTINGS_KEY_BUTTON_X, ty, button, TEXT_SCALE, br, bg, bb);
    }
    font_draw_bgr8(buf, w, h, w / 2 - font_text_width(FIXED_TEXT, 1) / 2, SETTINGS_FIXED_Y,
                   FIXED_TEXT, 1, HINT_GREY, HINT_GREY, HINT_GREY);
    centred(buf, w, h, w / 2, SETTINGS_HINT_Y, s->waiting ? "TOUCH TO STOP" : "A CHANGE  B BACK",
            HINT_GREY, HINT_GREY, HINT_GREY);
}

/* Row 7-06: each stat's name in grey and its value in white, ending at
 * STATS_VALUE_X; NO WORLD OPEN with no world's stats. */
static void stats_page(unsigned char *buf, int w, int h, const Settings *s)
{
    char text[STATS_TEXT];
    int i;

    centred(buf, w, h, w / 2, SETTINGS_TITLE_Y, "STATS", 255, 255, 255);
    for (i = s->more ? SETTINGS_STATS_PER_PAGE : 0; s->stats != NULL && i < STATS_COUNT &&
                                                   i < (s->more ? 2 : 1) * SETTINGS_STATS_PER_PAGE; i++) {
        int ty = SETTINGS_STATS_Y0 + (i - (s->more ? SETTINGS_STATS_PER_PAGE : 0)) * SETTINGS_STATS_H + 2;

        stats_value_text(s->stats, i, text);
        font_draw_bgr8(buf, w, h, SETTINGS_LABEL_X, ty, stats_name(i), TEXT_SCALE, NAME_GREY,
                       NAME_GREY, NAME_GREY);
        font_draw_bgr8(buf, w, h, SETTINGS_STATS_VALUE_X - font_text_width(text, TEXT_SCALE), ty,
                       text, TEXT_SCALE, 255, 255, 255);
    }
    if (s->stats == NULL)
        centred(buf, w, h, w / 2, SETTINGS_STATS_NONE_Y, "NO WORLD OPEN", 255, 255, 255);
    centred(buf, w, h, w / 2, SETTINGS_HINT_Y, s->more ? "R ACHIEVEMENTS  B BACK" : "R MORE  B BACK",
            HINT_GREY, HINT_GREY, HINT_GREY); /* row 7-07, MECH-24: R turns the page */
}

/* Row 7-12: BUILT-IN, each pack, MAKE TEMPLATE, the chosen row gold on
 * its band and ON by the pack in use; what the last try did under them. */
static void pack_page(unsigned char *buf, int w, int h, const Settings *s)
{
    char text[TEXPACK_NAME_SIZE];
    int r;

    centred(buf, w, h, w / 2, SETTINGS_TITLE_Y, "TEXTURES", 255, 255, 255);
    for (r = 0; r < settings_pack_rows(s); r++) {
        int y0 = SETTINGS_PACK_Y0 + r * SETTINGS_PACK_H;
        int ty = y0 + (SETTINGS_PACK_H - FONT_H * TEXT_SCALE) / 2;
        unsigned char nr = NAME_GREY, ng = NAME_GREY, nb = NAME_GREY;

        if (r == s->pack_row) {
            rect(buf, w, h, 0, y0, w, SETTINGS_PACK_H, SETTINGS_ROW_R, SETTINGS_ROW_G,
                 SETTINGS_ROW_B);
            nr = SETTINGS_GOLD_R;
            ng = SETTINGS_GOLD_G;
            nb = SETTINGS_GOLD_B;
        }
        settings_pack_row_text(s, r, text);
        font_draw_bgr8(buf, w, h, SETTINGS_LABEL_X, ty, text, TEXT_SCALE, nr, ng, nb);
        if (settings_pack_in_use(s, r))
            font_draw_bgr8(buf, w, h, SETTINGS_PACK_ON_X - font_text_width("ON", TEXT_SCALE), ty,
                           "ON", TEXT_SCALE, 255, 255, 255);
    }
    centred(buf, w, h, w / 2, SETTINGS_PACK_STATUS_Y, texpack_status_text(s->pack_status), 255,
            255, 255);
    centred(buf, w, h, w / 2, SETTINGS_HINT_Y, "A USE  B BACK", HINT_GREY, HINT_GREY, HINT_GREY);
}

/* v0.4.0: the MORE SETTINGS page, each row as the list's. */
static const char *const MORE_NAMES[SETTINGS_MORE_ROWS] = { "LARGE TEXT", "FIELD OF VIEW", "DEAD ZONE" };

static void more_page(unsigned char *buf, int w, int h, const Settings *s)
{
    char text[SETTINGS_TEXT];
    int r;

    centred(buf, w, h, w / 2, SETTINGS_TITLE_Y, "MORE SETTINGS", 255, 255, 255);
    for (r = 0; r < SETTINGS_MORE_ROWS; r++) {
        int y0 = SETTINGS_ROW_Y0 + r * SETTINGS_ROW_H;
        int ty = y0 + (SETTINGS_ROW_H - FONT_H * TEXT_SCALE) / 2;
        bool chosen = r == s->more_row;
        unsigned char n = chosen ? 0 : NAME_GREY, v = chosen ? 0 : 255;

        if (chosen)
            rect(buf, w, h, 0, y0, w, SETTINGS_ROW_H, SETTINGS_ROW_R, SETTINGS_ROW_G, SETTINGS_ROW_B);
        font_draw_bgr8(buf, w, h, SETTINGS_LABEL_X, ty, MORE_NAMES[r], TEXT_SCALE,
                       chosen ? SETTINGS_GOLD_R : n, chosen ? SETTINGS_GOLD_G : n, chosen ? SETTINGS_GOLD_B : n);
        arrow(buf, w, h, SETTINGS_LESS_X, y0, -1);
        arrow(buf, w, h, SETTINGS_MORE_X, y0, 1);
        settings_more_value_text(s, r, text);
        centred(buf, w, h, SETTINGS_VALUE_X, ty, text, chosen ? SETTINGS_GOLD_R : v,
                chosen ? SETTINGS_GOLD_G : v, chosen ? SETTINGS_GOLD_B : v);
    }
    centred(buf, w, h, w / 2, SETTINGS_HINT_Y, "A CHANGE  B BACK", HINT_GREY, HINT_GREY, HINT_GREY);
}

void settings_draw_bgr8(unsigned char *buf, int w, int h, const Settings *s)
{
    fb_fill_bgr8(buf, w * h, SETTINGS_BG_R, SETTINGS_BG_G, SETTINGS_BG_B);
    if (s->controls)
        controls(buf, w, h, s);
    else if (s->stats_page && s->goals) /* row 7-07: no world's stats, no world */
        achieve_page_draw_bgr8(buf, w, h, s->stats != NULL ? achieve_live() : NULL, s->more);
    else if (s->stats_page)
        stats_page(buf, w, h, s);
    else if (s->pack_page)
        pack_page(buf, w, h, s);
    else if (s->more_page) /* v0.4.0 */
        more_page(buf, w, h, s);
    else if (s->outfit_page) /* row 7-09 */
        settings_outfit_draw_bgr8(buf, w, h, s);
    else
        list(buf, w, h, s);
}
