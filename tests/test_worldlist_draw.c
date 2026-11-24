#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "font.h"
#include "framebuffer.h"
#include "newworld.h"
#include "saveui.h"
#include "settings.h"
#include "test.h"
#include "worldlist.h"

/* Row 2-05: the world list and its delete screen as drawn (split from
 * test_worldlist.c, which checks the choosing, rows and buttons); row
 * 2-07: the backup buttons, the restore and replace screens, the notes;
 * row 5-01: each world's game mode, small and grey at its row's right. */

#define BW 320
#define BH 240
#define GUARD 64
#define ROWS WORLDLIST_ROWS

static unsigned char s_pic[BW * BH * 3 + GUARD];
static unsigned char s_ref[BW * BH * 3];
static unsigned char s_was[BW * BH * 3];
static int s_backed; /* check_list(): the chosen world has a backup */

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

static int is_bg(int x, int y)
{
    return is_rgb(at(s_pic, x, y), SETTINGS_BG_R, SETTINGS_BG_G, SETTINGS_BG_B);
}

/* The pixels in columns x0..x1-1, rows y0..y1-1 that differ from text drawn
 * by the font alone from (tx, ty) on colour (br, bg, bb); *lit the text's
 * own pixels there, so empty text cannot pass. */
static int text_wrong(int x0, int x1, int y0, int y1, int tx, int ty, const char *text, int scale,
                      int r, int g, int b, int br, int bg, int bb, int *lit)
{
    int x, y, wrong = 0;

    fb_fill_bgr8(s_ref, BW * BH, (unsigned char)br, (unsigned char)bg, (unsigned char)bb);
    font_draw_bgr8(s_ref, BW, BH, tx, ty, text, scale, (unsigned char)r, (unsigned char)g,
                   (unsigned char)b);
    *lit = 0;
    for (y = y0; y < y1; y++)
        for (x = x0; x < x1; x++) {
            *lit += is_rgb(at(s_ref, x, y), r, g, b);
            wrong += memcmp(at(s_pic, x, y), at(s_ref, x, y), 3) != 0;
        }
    return wrong;
}

/* The background on every pixel one step round the box at (x0, y0). */
static int ring_bg(int x0, int y0, int w, int h)
{
    int x, y, ok = 1;

    for (x = x0 - 1; x <= x0 + w; x++)
        ok &= is_bg(x, y0 - 1) && is_bg(x, y0 + h);
    for (y = y0; y < y0 + h; y++)
        ok &= is_bg(x0 - 1, y) && is_bg(x0 + w, y);
    return ok;
}

/* Row y0 (chosen: blue) against its colour, the name white at twice the
 * font's size from its left, and the mode's word (gamemode_word(), none
 * for a mode that is not one) grey at the font's size, its right end
 * WORLDLIST_MODE_INSET in from the row's right, both in the row's middle;
 * *name_lit and *mode_lit their own pixels. */
static int row_wrong(int y0, int chosen, const char *name, GameMode mode, int *name_lit,
                     int *mode_lit)
{
    int x, y, wrong = 0;
    int r = chosen ? NEWWORLD_PLAY_R : NEWWORLD_BUTTON_R;
    int g = chosen ? NEWWORLD_PLAY_G : NEWWORLD_BUTTON_G;
    int b = chosen ? NEWWORLD_PLAY_B : NEWWORLD_BUTTON_B;
    const char *word = mode < GAMEMODE_COUNT ? gamemode_word(mode) : "";
    int wx = WORLDLIST_ROW_X + WORLDLIST_ROW_W - WORLDLIST_MODE_INSET - font_text_width(word, 1);

    fb_fill_bgr8(s_ref, BW * BH, (unsigned char)r, (unsigned char)g, (unsigned char)b);
    font_draw_bgr8(s_ref, BW, BH, WORLDLIST_ROW_X + WORLDLIST_NAME_INSET,
                   y0 + (WORLDLIST_ROW_H - FONT_H * 2) / 2, name, 2, 255, 255, 255);
    *name_lit = 0;
    for (y = y0; y < y0 + WORLDLIST_ROW_H; y++)
        for (x = WORLDLIST_ROW_X; x < WORLDLIST_ROW_X + WORLDLIST_ROW_W; x++)
            *name_lit += is_rgb(at(s_ref, x, y), 255, 255, 255);
    if (word[0] != '\0')
        font_draw_bgr8(s_ref, BW, BH, wx, y0 + (WORLDLIST_ROW_H - FONT_H) / 2, word, 1,
                       WORLDLIST_MODE_GREY, WORLDLIST_MODE_GREY, WORLDLIST_MODE_GREY);
    *mode_lit = 0;
    for (y = y0; y < y0 + WORLDLIST_ROW_H; y++)
        for (x = WORLDLIST_ROW_X; x < WORLDLIST_ROW_X + WORLDLIST_ROW_W; x++) {
            *mode_lit += is_rgb(at(s_ref, x, y), WORLDLIST_MODE_GREY, WORLDLIST_MODE_GREY,
                                WORLDLIST_MODE_GREY);
            wrong += memcmp(at(s_pic, x, y), at(s_ref, x, y), 3) != 0;
        }
    return wrong;
}

/* A button at (x0, y0): its colour, its words white in the middle, the
 * background round it. */
static void check_button(int x0, int y0, const char *text, int r, int g, int b)
{
    int lit, ty = y0 + (WORLDLIST_BUTTON_H - FONT_H * 2) / 2;

    CHECK_EQ_INT(text_wrong(x0, x0 + WORLDLIST_BUTTON_W, y0, y0 + WORLDLIST_BUTTON_H,
                            x0 + WORLDLIST_BUTTON_W / 2 - font_text_width(text, 2) / 2, ty, text,
                            2, 255, 255, 255, r, g, b, &lit), 0);
    CHECK_EQ_INT(lit > 60, 1);
    CHECK_EQ_INT(ring_bg(x0, y0, WORLDLIST_BUTTON_W, WORLDLIST_BUTTON_H), 1);
}

static void draw_list(const WorldList *l, char names[ROWS][WORLDNAME_SIZE],
                      const GameMode modes[ROWS])
{
    int n, guard_ok = 1;

    memset(s_pic, 0x77, sizeof s_pic);
    memset(s_pic + BW * BH * 3, 0xA5, GUARD);
    worldlist_draw_bgr8(s_pic, BW, BH, l, (const char(*)[WORLDNAME_SIZE])names, modes);
    for (n = 0; n < GUARD; n++)
        guard_ok &= s_pic[BW * BH * 3 + n] == 0xA5;
    CHECK_EQ_INT(guard_ok, 1);
}

/* The list drawn: "WORLDS" and the count, a row for each world shown (the
 * chosen one blue) with its name and its mode's word, the buttons
 * (RESTORE only if s_backed), background elsewhere (empty rows too,
 * whatever names[] and modes[] hold for them). */
static void check_list(int count, int sel, char names[ROWS][WORLDNAME_SIZE],
                       const GameMode modes[ROWS])
{
    WorldList l;
    char text[32];
    int i, x, y, lit, mode_lit, wrong, white, grey, bg_ok = 1;
    int band = WORLDLIST_TITLE_Y + FONT_H * 2;

    worldlist_init(&l, count, sel);
    l.backed_up = s_backed != 0;
    draw_list(&l, names, modes);
    /* The title band against both lines drawn alone. */
    snprintf(text, sizeof text, "%d OF %d", count > 0 ? l.sel + 1 : 0, count);
    fb_fill_bgr8(s_ref, BW * BH, SETTINGS_BG_R, SETTINGS_BG_G, SETTINGS_BG_B);
    font_draw_bgr8(s_ref, BW, BH, WORLDLIST_TITLE_X, WORLDLIST_TITLE_Y, "WORLDS", 2, 255, 255, 255);
    font_draw_bgr8(s_ref, BW, BH, WORLDLIST_COUNT_RIGHT - font_text_width(text, 2),
                   WORLDLIST_TITLE_Y, text, 2, 200, 200, 200);
    wrong = white = grey = 0;
    for (y = 0; y < band; y++)
        for (x = 0; x < BW; x++) {
            wrong += memcmp(at(s_pic, x, y), at(s_ref, x, y), 3) != 0;
            white += is_rgb(at(s_pic, x, y), 255, 255, 255);
            grey += is_rgb(at(s_pic, x, y), 200, 200, 200);
        }
    CHECK_EQ_INT(wrong, 0);
    CHECK_EQ_INT(white > 60 && grey > 40, 1);
    /* The rows. */
    for (i = 0; i < ROWS && l.top + i < count; i++) {
        int y0 = WORLDLIST_ROW_Y + i * WORLDLIST_ROW_STEP, chosen = l.top + i == l.sel;

        CHECK_EQ_INT(row_wrong(y0, chosen, names[i], modes[i], &lit, &mode_lit), 0);
        CHECK_EQ_INT(lit > 8, 1);
        CHECK_EQ_INT(modes[i] < GAMEMODE_COUNT ? mode_lit > 20 : mode_lit == 0, 1);
        CHECK_EQ_INT(ring_bg(WORLDLIST_ROW_X, y0, WORLDLIST_ROW_W, WORLDLIST_ROW_H), 1);
    }
    check_button(WORLDLIST_LEFT_X, WORLDLIST_TOP_Y, "A  OPEN", NEWWORLD_PLAY_R, NEWWORLD_PLAY_G,
                 NEWWORLD_PLAY_B);
    check_button(WORLDLIST_RIGHT_X, WORLDLIST_TOP_Y, "X  NEW", NEWWORLD_BUTTON_R,
                 NEWWORLD_BUTTON_G, NEWWORLD_BUTTON_B);
    check_button(WORLDLIST_LEFT_X, WORLDLIST_LOW_Y, "Y  RENAME", NEWWORLD_BUTTON_R,
                 NEWWORLD_BUTTON_G, NEWWORLD_BUTTON_B);
    check_button(WORLDLIST_RIGHT_X, WORLDLIST_LOW_Y, "L  DELETE", NEWWORLD_BUTTON_R,
                 NEWWORLD_BUTTON_G, NEWWORLD_BUTTON_B);
    check_button(WORLDLIST_LEFT_X, WORLDLIST_BACKUP_Y, "R  BACK UP", NEWWORLD_BUTTON_R,
                 NEWWORLD_BUTTON_G, NEWWORLD_BUTTON_B);
    if (s_backed)
        check_button(WORLDLIST_RIGHT_X, WORLDLIST_BACKUP_Y, "B  RESTORE", NEWWORLD_BUTTON_R,
                     NEWWORLD_BUTTON_G, NEWWORLD_BUTTON_B);
    for (y = band; y < BH; y++)
        for (x = 0; x < BW; x++) {
            WorldListButton b = worldlist_button_at(x, y);

            if (worldlist_row_at(&l, x, y) < 0 &&
                (b == WORLDLIST_NONE || (b == WORLDLIST_RESTORE && !s_backed)))
                bg_ok &= is_bg(x, y);
        }
    CHECK_EQ_INT(bg_ok, 1);
}

static void test_draw(void)
{
    char names[ROWS][WORLDNAME_SIZE] = { "WORLD 1", "MY HOUSE", "WWWWWWWWWWWWWWWW", "-" };
    char junk[ROWS][WORLDNAME_SIZE] = { "A", "JUNK ROW", "JUNK ROW", "JUNK ROW" };
    const GameMode modes[ROWS] = { GAMEMODE_SURVIVAL, GAMEMODE_CREATIVE, GAMEMODE_CREATIVE,
                                   GAMEMODE_SURVIVAL };
    const GameMode odd[ROWS] = { GAMEMODE_CREATIVE, GAMEMODE_COUNT, (GameMode)7,
                                 GAMEMODE_CREATIVE }; /* rows 1, 2: world.dat unread */
    WorldList l;
    int i;

    check_list(4, 0, names, modes);
    check_list(4, 3, names, modes);
    check_list(9, 7, names, modes); /* "8 OF 9", rows 4..7 */
    check_list(9999, 9998, names, modes);
    check_list(4, 1, names, odd);   /* no word for a mode that is not one */
    check_list(1, 0, junk, modes);  /* the junk in rows 1..3 is not drawn */
    check_list(2, 1, junk, odd);
    check_list(0, 0, junk, modes);  /* "0 OF 0", no rows */
    s_backed = 1;                   /* with a backup: RESTORE too */
    check_list(4, 0, names, modes);
    check_list(9, 7, names, modes);
    check_list(1, 0, junk, modes);
    s_backed = 0;
    /* A backup changes RESTORE's box and nothing else. */
    worldlist_init(&l, 4, 2);
    draw_list(&l, names, modes);
    memcpy(s_was, s_pic, BW * BH * 3);
    l.backed_up = true;
    draw_list(&l, names, modes);
    {
        int x, y, box_diff = 0, other_same = 1;

        for (y = 0; y < BH; y++)
            for (x = 0; x < BW; x++) {
                int same = memcmp(at(s_was, x, y), at(s_pic, x, y), 3) == 0;

                if (worldlist_button_at(x, y) == WORLDLIST_RESTORE)
                    box_diff += !same;
                else
                    other_same &= same;
            }
        CHECK_EQ_INT(other_same, 1);
        CHECK_EQ_INT(box_diff > WORLDLIST_BUTTON_W * WORLDLIST_BUTTON_H * 3 / 4, 1);
    }
    /* The chosen row is what changes between two choices. */
    worldlist_init(&l, 4, 0);
    draw_list(&l, names, modes);
    memcpy(s_ref, s_pic, BW * BH * 3);
    worldlist_choose(&l, 1);
    draw_list(&l, names, modes);
    {
        int x, y, rows_diff = 0, other_same = 1;

        for (y = WORLDLIST_ROW_Y; y < BH; y++)
            for (x = 0; x < BW; x++) {
                int same = memcmp(at(s_ref, x, y), at(s_pic, x, y), 3) == 0;
                int r = worldlist_row_at(&l, x, y);

                if (r == 0 || r == 1)
                    rows_diff += !same;
                else
                    other_same &= same;
            }
        CHECK_EQ_INT(other_same, 1);
        /* Every pixel of rows 0 and 1 bar their names' letters. */
        CHECK_EQ_INT(rows_diff > 2 * WORLDLIST_ROW_W * WORLDLIST_ROW_H * 3 / 4, 1);
    }
    for (i = 0; i < ROWS; i++)
        CHECK_EQ_INT(worldname_valid(names[i]), 1);
}

/* Row 5-01: one world's mode changes only the far right of its own row,
 * and the widest word never meets the longest name. */
static void test_mode_word(void)
{
    char names[ROWS][WORLDNAME_SIZE] = { "WWWWWWWWWWWWWWWW", "WWWWWWWWWWWWWWWW",
                                         "WWWWWWWWWWWWWWWW", "WWWWWWWWWWWWWWWW" };
    GameMode modes[ROWS] = { GAMEMODE_SURVIVAL, GAMEMODE_SURVIVAL, GAMEMODE_SURVIVAL,
                             GAMEMODE_SURVIVAL };
    int widest = font_text_width(gamemode_word(GAMEMODE_SURVIVAL), 1);
    int word_x, k, x, y, inside, outside;
    WorldList l;

    if (font_text_width(gamemode_word(GAMEMODE_CREATIVE), 1) > widest)
        widest = font_text_width(gamemode_word(GAMEMODE_CREATIVE), 1);
    word_x = WORLDLIST_ROW_X + WORLDLIST_ROW_W - WORLDLIST_MODE_INSET - widest;
    CHECK_EQ_INT(WORLDLIST_ROW_X + WORLDLIST_NAME_INSET + font_text_width(names[0], 2) + 8 <=
                     word_x, 1);
    CHECK_EQ_INT(FONT_H + 4 <= WORLDLIST_ROW_H, 1);
    for (k = 0; k < 2; k++) { /* row 2 chosen, then row 0 */
        worldlist_init(&l, 4, k == 0 ? 2 : 0);
        modes[1] = GAMEMODE_SURVIVAL;
        draw_list(&l, names, modes);
        memcpy(s_was, s_pic, BW * BH * 3);
        modes[1] = GAMEMODE_CREATIVE;
        draw_list(&l, names, modes);
        inside = outside = 0;
        for (y = 0; y < BH; y++)
            for (x = 0; x < BW; x++) {
                int same = memcmp(at(s_was, x, y), at(s_pic, x, y), 3) == 0;
                int y1 = WORLDLIST_ROW_Y + WORLDLIST_ROW_STEP;

                if (worldlist_row_at(&l, x, y) == 1 && x >= word_x && y >= y1 &&
                    y < y1 + WORLDLIST_ROW_H)
                    inside += !same;
                else
                    outside += !same;
            }
        CHECK_EQ_INT(outside, 0);
        CHECK_EQ_INT(inside > 10, 1);
    }
}

void test_worldlist_draw(void)
{
    test_draw();
    test_mode_word();
    test_worldlist_ask();
}
