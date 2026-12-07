#include <stdio.h>
#include <string.h>

#include "font.h"
#include "framebuffer.h"
#include "settings.h"
#include "test.h"

/* Rows 2-02, 7-02 and 7-03: the settings screen's picture and its controls page. */

#define BW 320
#define BH 240
#define GUARD 64

static unsigned char s_pic[BW * BH * 3 + GUARD];
static unsigned char s_ref[BW * BH * 3];

/* Screen pixel (x, y) of a picture kept the way fb_put_bgr8() describes:
 * column by column, bottom row first, blue green red. */
static const unsigned char *at(const unsigned char *buf, int x, int y)
{
    return &buf[(x * BH + (BH - 1 - y)) * 3];
}

static int is_rgb(const unsigned char *p, int r, int g, int b)
{
    return p[0] == b && p[1] == g && p[2] == r;
}

static int is_gold(const unsigned char *p)
{
    return is_rgb(p, SETTINGS_GOLD_R, SETTINGS_GOLD_G, SETTINGS_GOLD_B);
}

/* Pixels in the box x0..x1-1, y0..y1-1 whose colour is gold. */
static int gold_in(int x0, int y0, int x1, int y1)
{
    int x, y, n = 0;

    for (y = y0; y < y1; y++)
        for (x = x0; x < x1; x++)
            n += is_gold(at(s_pic, x, y));
    return n;
}

/* Does the band of rows y0..y1-1 of the settings picture match text drawn
 * by the font alone, its middle column on the screen's (BW / 2), on the
 * background? Counts the pixels that differ, and the text's own pixels so
 * an empty line cannot pass. */
static int s_line_x1 = BW; /* line_wrong() looks left of this (row 7-11: the PHOTO box) */
static int s_line_x0 = 0;  /* ...and from this (v0.4.0: the MORE tab) */

static int line_wrong(int y0, int y1, const char *text, int scale, int r, int g, int b, int *lit)
{
    int x, y, wrong = 0;

    fb_fill_bgr8(s_ref, BW * BH, SETTINGS_BG_R, SETTINGS_BG_G, SETTINGS_BG_B);
    font_draw_bgr8(s_ref, BW, BH, BW / 2 - font_text_width(text, scale) / 2, y0, text, scale,
                   (unsigned char)r, (unsigned char)g, (unsigned char)b);
    *lit = 0;
    for (y = y0; y < y1; y++)
        for (x = s_line_x0; x < s_line_x1; x++) {
            *lit += is_rgb(at(s_ref, x, y), r, g, b);
            wrong += memcmp(at(s_pic, x, y), at(s_ref, x, y), 3) != 0;
        }
    return wrong;
}

#define TEXT_H (FONT_H * 2)
#define ROW_TOP(r) (SETTINGS_ROW_Y0 + (r) * SETTINGS_ROW_H)

static void draw(const Settings *s)
{
    memset(s_pic, 0x77, sizeof s_pic);
    settings_draw_bgr8(s_pic, BW, BH, s);
}

static int guard_kept(void)
{
    int i;

    for (i = BW * BH * 3; i < (int)sizeof s_pic; i++)
        if (s_pic[i] != 0x77)
            return 0;
    return 1;
}

/* Pixels of the box x0..x1-1, y0..y1-1 that are (r, g, b). */
static int count_rgb(int x0, int y0, int x1, int y1, int r, int g, int b)
{
    int x, y, n = 0;

    for (y = y0; y < y1; y++)
        for (x = x0; x < x1; x++)
            n += is_rgb(at(s_pic, x, y), r, g, b);
    return n;
}

static void test_draw_list(void)
{
    Settings s;
    int r, lit, box_y;

    settings_init(&s);
    s.new3ds = true; /* row 7-13: NEW 3DS SPEED has boxes too */
    s.row = SETTINGS_SOUND;
    draw(&s);
    CHECK_EQ_INT(guard_kept(), 1);
    s_line_x1 = PHOTO_TAB_X; /* the PHOTO box is test_photo.c's */
    s_line_x0 = SETTINGS_MORE_TAB_X + SETTINGS_MORE_TAB_W; /* the MORE tab is test_more_page.c's */
    CHECK_EQ_INT(line_wrong(SETTINGS_TITLE_Y, SETTINGS_TITLE_Y + TEXT_H, "SETTINGS", 2, 255, 255,
                            255, &lit), 0);
    s_line_x1 = BW;
    s_line_x0 = 0;
    CHECK_EQ_INT(lit > 0, 1);
    CHECK_EQ_INT(line_wrong(SETTINGS_HINT_Y, SETTINGS_HINT_Y + TEXT_H, "SELECT TO CLOSE", 2, 150,
                            150, 150, &lit), 0);
    CHECK_EQ_INT(lit > 0, 1);
    for (r = 0; r < SETTINGS_ROWS; r++) {
        int y0 = ROW_TOP(r), y1 = y0 + SETTINGS_ROW_H;
        int chosen = r == SETTINGS_SOUND;
        int name_gold = gold_in(0, y0, SETTINGS_LESS_X, y1);
        int value_gold = gold_in(SETTINGS_LESS_X + SETTINGS_ARROW_W, y0, SETTINGS_MORE_X, y1);
        int white = count_rgb(SETTINGS_LESS_X + SETTINGS_ARROW_W, y0, SETTINGS_MORE_X, y1, 255,
                              255, 255);
        const unsigned char *bg = at(s_pic, 1, y0 + 1);

        CHECK_EQ_INT(name_gold > 0, chosen);
        CHECK_EQ_INT(value_gold > 0, chosen);
        CHECK_EQ_INT(white > 0, !chosen); /* a value is drawn on every row */
        CHECK_EQ_INT(chosen ? is_rgb(bg, SETTINGS_ROW_R, SETTINGS_ROW_G, SETTINGS_ROW_B)
                            : is_rgb(bg, SETTINGS_BG_R, SETTINGS_BG_G, SETTINGS_BG_B), 1);
        /* Arrow boxes, grey with a white arrow, on every row but the four that open a page. */
        box_y = y0 + (SETTINGS_ROW_H - 1) / 2;
        CHECK_EQ_INT(is_rgb(at(s_pic, SETTINGS_LESS_X + 3, y0 + 3), 84, 84, 84),
                     r < SETTINGS_CONTROLS);
        CHECK_EQ_INT(is_rgb(at(s_pic, SETTINGS_MORE_X + 3, y0 + 3), 84, 84, 84),
                     r < SETTINGS_CONTROLS);
        CHECK_EQ_INT(count_rgb(SETTINGS_LESS_X, y0, SETTINGS_LESS_X + SETTINGS_ARROW_W, y1, 255,
                               255, 255) > 0, r < SETTINGS_CONTROLS);
        CHECK_EQ_INT(count_rgb(SETTINGS_MORE_X, y0, BW, y1, 255, 255, 255) > 0,
                     r < SETTINGS_CONTROLS);
        if (r < SETTINGS_CONTROLS) {
            /* The left arrow points left (its tall end on the right), the right one right. */
            int lx = SETTINGS_LESS_X + SETTINGS_ARROW_W / 2 - 2; /* the tip: HALF / 2 left of the middle */
            int mx = SETTINGS_MORE_X + SETTINGS_ARROW_W / 2 + 2;

            /* OPT-3: 5 rows each way (11 tall), in the box of a 15-high row */
            CHECK_EQ_INT(is_rgb(at(s_pic, lx + 5, box_y - 5), 255, 255, 255), 1);
            CHECK_EQ_INT(is_rgb(at(s_pic, lx, box_y - 5), 84, 84, 84), 1);
            CHECK_EQ_INT(is_rgb(at(s_pic, mx - 5, box_y + 5), 255, 255, 255), 1);
            CHECK_EQ_INT(is_rgb(at(s_pic, mx, box_y + 5), 84, 84, 84), 1);
            CHECK_EQ_INT(is_rgb(at(s_pic, lx + 6, y0 + 1), 255, 255, 255), 0); /* not past the box */
            CHECK_EQ_INT(is_rgb(at(s_pic, mx - 6, y1 - 2), 255, 255, 255), 0);
        }
    }
}

/* The value shown on row r changes with its setting. */
static void test_draw_values(void)
{
    static unsigned char before[BW * BH * 3];
    Settings s;
    int y0 = ROW_TOP(SETTINGS_FPS), x0 = SETTINGS_LESS_X + SETTINGS_ARROW_W, x, y, diff = 0;

    settings_init(&s);
    draw(&s);
    memcpy(before, s_pic, sizeof before);
    s.fps = false;
    draw(&s);
    for (y = 0; y < BH; y++)
        for (x = 0; x < BW; x++) {
            int d = memcmp(at(s_pic, x, y), at(before, x, y), 3) != 0;
            int inside = y >= y0 && y < y0 + SETTINGS_ROW_H && x >= x0 && x < SETTINGS_MORE_X;

            diff += d;
            if (d && !inside)
                diff += 100000; /* nothing else moves */
        }
    CHECK_EQ_INT(diff > 0 && diff < 100000, 1);
}

/* Does controls-page row r match its name at LABEL_X and button at
 * KEY_BUTTON_X (gold on the chosen row's band, else grey and white) and
 * nothing else, the whole width across? Counts the pixels that differ;
 * *lit counts the text's own, so an empty row cannot pass. */
static int key_row_wrong(int r, const char *name, const char *button, int chosen, int *lit)
{
    int y0 = SETTINGS_KEY_Y0 + r * SETTINGS_KEY_H;
    int ty = y0 + (SETTINGS_KEY_H - TEXT_H) / 2;
    int x, y, wrong = 0;
    unsigned char nr = 200, nb = 200, ng = 200, br = 255, bg = 255, bb = 255;

    fb_fill_bgr8(s_ref, BW * BH, SETTINGS_BG_R, SETTINGS_BG_G, SETTINGS_BG_B);
    if (chosen) {
        for (y = y0; y < y0 + SETTINGS_KEY_H; y++)
            for (x = 0; x < BW; x++)
                fb_put_bgr8(s_ref, BW, BH, x, y, SETTINGS_ROW_R, SETTINGS_ROW_G, SETTINGS_ROW_B);
        nr = br = SETTINGS_GOLD_R;
        ng = bg = SETTINGS_GOLD_G;
        nb = bb = SETTINGS_GOLD_B;
    }
    font_draw_bgr8(s_ref, BW, BH, SETTINGS_LABEL_X, ty, name, 2, nr, ng, nb);
    font_draw_bgr8(s_ref, BW, BH, SETTINGS_KEY_BUTTON_X, ty, button, 2, br, bg, bb);
    *lit = 0;
    for (y = y0; y < y0 + SETTINGS_KEY_H; y++)
        for (x = 0; x < BW; x++) {
            *lit += memcmp(at(s_ref, x, y), at(s_ref, 0, y), 3) != 0;
            wrong += memcmp(at(s_pic, x, y), at(s_ref, x, y), 3) != 0;
        }
    return wrong;
}

/* Row 7-03: the controls page lists each action and its button. */
static void test_draw_controls(void)
{
    static const char *const names[KEYMAP_ACTIONS] = {
        "LOOK UP", "LOOK DOWN", "LOOK LEFT", "LOOK RIGHT", "BREAK OR HIT", "PLACE OR USE",
        "SNEAK OR EXIT", "CAMERA VIEW", "PREVIOUS SLOT", "NEXT SLOT",
    };
    static const char *const buttons[KEYMAP_ACTIONS] = { "X", "B", "Y", "A", "R", "L",
                                                         "D-PAD DOWN", "D-PAD UP", "ZL", "ZR" };
    Settings s;
    int r, lit;

    settings_init(&s);
    s.open = s.controls = true;
    draw(&s);
    CHECK_EQ_INT(guard_kept(), 1);
    CHECK_EQ_INT(line_wrong(SETTINGS_TITLE_Y, SETTINGS_TITLE_Y + TEXT_H, "CONTROLS", 2, 255, 255,
                            255, &lit), 0);
    CHECK_EQ_INT(lit > 0, 1);
    for (r = 0; r < KEYMAP_ACTIONS; r++) {
        CHECK_EQ_INT(key_row_wrong(r, names[r], buttons[r], r == 0, &lit), 0);
        CHECK_EQ_INT(lit > 0, 1);
    }
    CHECK_EQ_INT(key_row_wrong(SETTINGS_KEY_RESET, "RESET ALL", "", 0, &lit), 0);
    CHECK_EQ_INT(lit > 0, 1);
    CHECK_EQ_INT(line_wrong(SETTINGS_FIXED_Y, SETTINGS_FIXED_Y + FONT_H,
                            "PAD WALK  C STICK LOOK  START QUIT  SELECT MENU", 1, 150, 150, 150,
                            &lit), 0);
    CHECK_EQ_INT(lit > 0, 1);
    CHECK_EQ_INT(line_wrong(SETTINGS_HINT_Y, SETTINGS_HINT_Y + TEXT_H, "A CHANGE  B BACK", 2, 150,
                            150, 150, &lit), 0);
    CHECK_EQ_INT(lit > 0, 1);
    CHECK_EQ_INT(count_rgb(0, SETTINGS_ROW_Y0, BW, SETTINGS_HINT_Y, 84, 84, 84), 0); /* no boxes */
    /* Everything fits: rows, then the fixed line, then the hint; the
     * longest names end before the buttons, the longest button on screen. */
    CHECK_EQ_INT(SETTINGS_KEY_Y0 + SETTINGS_KEY_ROWS * SETTINGS_KEY_H <= SETTINGS_FIXED_Y, 1);
    CHECK_EQ_INT(SETTINGS_FIXED_Y + FONT_H <= SETTINGS_HINT_Y, 1);
    CHECK_EQ_INT(SETTINGS_LABEL_X + font_text_width("SNEAK OR EXIT", 2) < SETTINGS_KEY_BUTTON_X,
                 1);
    CHECK_EQ_INT(SETTINGS_KEY_BUTTON_X + font_text_width("D-PAD RIGHT", 2) <= BW, 1);
    /* Row 7-13: eleven rows, each as high as its text; nine on the list. */
    CHECK_EQ_INT(SETTINGS_KEY_ROWS, 11);
    CHECK_EQ_INT(TEXT_H <= SETTINGS_KEY_H, 1);
    CHECK_EQ_INT(SETTINGS_LABEL_X + font_text_width("PREVIOUS SLOT", 2) < SETTINGS_KEY_BUTTON_X,
                 1);
    CHECK_EQ_INT(SETTINGS_ROW_Y0 + SETTINGS_ROWS * SETTINGS_ROW_H <= SETTINGS_HINT_Y, 1);

    /* Waiting: the chosen row asks for a button; the hint says how to stop. */
    s.key_row = KEYMAP_BREAK;
    s.waiting = true;
    draw(&s);
    CHECK_EQ_INT(key_row_wrong(KEYMAP_BREAK, "BREAK OR HIT", "PRESS ONE", 1, &lit), 0);
    CHECK_EQ_INT(key_row_wrong(0, "LOOK UP", "X", 0, &lit), 0);
    CHECK_EQ_INT(line_wrong(SETTINGS_HINT_Y, SETTINGS_HINT_Y + TEXT_H, "TOUCH TO STOP", 2, 150,
                            150, 150, &lit), 0);
    /* A changed button shows, both sides of the swap. */
    s.waiting = false;
    keymap_assign(&s.keys, KEYMAP_BREAK, KEYMAP_DRIGHT);
    keymap_assign(&s.keys, KEYMAP_SNEAK, KEYMAP_A);
    s.key_row = SETTINGS_KEY_RESET;
    draw(&s);
    CHECK_EQ_INT(key_row_wrong(KEYMAP_BREAK, "BREAK OR HIT", "D-PAD RIGHT", 0, &lit), 0);
    CHECK_EQ_INT(key_row_wrong(KEYMAP_SNEAK, "SNEAK OR EXIT", "A", 0, &lit), 0);
    CHECK_EQ_INT(key_row_wrong(KEYMAP_LOOK_RIGHT, "LOOK RIGHT", "D-PAD DOWN", 0, &lit), 0);
    CHECK_EQ_INT(key_row_wrong(SETTINGS_KEY_RESET, "RESET ALL", "", 1, &lit), 0);
}

void test_settings_draw(void)
{
    test_draw_list();
    test_draw_values();
    test_draw_controls();
}
