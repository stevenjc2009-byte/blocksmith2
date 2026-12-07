#include "newworld.h"

#include <stdio.h>

#include "font.h"
#include "mech_rules.h"
#include "framebuffer.h"
#include "seed.h"

#define TITLE_SCALE 3
#define TEXT_SCALE 2

/* Is (x, y) on the box at (x0, y0), bw x bh? */
static int on_box(int x, int y, int x0, int y0, int bw, int bh)
{
    return x >= x0 && x < x0 + bw && y >= y0 && y < y0 + bh;
}

NewWorldButton newworld_button_at(int x, int y, bool back, GameMode mode)
{
    if (back && on_box(x, y, NEWWORLD_BACK_X, NEWWORLD_BACK_Y, NEWWORLD_BACK_W, NEWWORLD_BACK_H))
        return NEWWORLD_BACK;
    if (mode == GAMEMODE_SURVIVAL &&
        on_box(x, y, NEWWORLD_DIFF_X, NEWWORLD_MECH_Y, NEWWORLD_DIFF_W, NEWWORLD_MECH_H))
        return NEWWORLD_DIFF;
    if (mode == GAMEMODE_SURVIVAL &&
        on_box(x, y, NEWWORLD_RULES_X, NEWWORLD_MECH_Y, NEWWORLD_RULES_W, NEWWORLD_MECH_H))
        return NEWWORLD_RULES;
    if (on_box(x, y, NEWWORLD_BUTTON_X, NEWWORLD_RANDOM_Y, NEWWORLD_HALF_W, NEWWORLD_BUTTON_H))
        return NEWWORLD_RANDOM;
    if (on_box(x, y, NEWWORLD_TYPE_X, NEWWORLD_TYPE_Y, NEWWORLD_HALF_W, NEWWORLD_BUTTON_H))
        return NEWWORLD_TYPE;
    if (on_box(x, y, NEWWORLD_BUTTON_X, NEWWORLD_MODE_Y, NEWWORLD_BUTTON_W, NEWWORLD_BUTTON_H))
        return NEWWORLD_MODE;
    if (mode == GAMEMODE_SURVIVAL &&
        on_box(x, y, NEWWORLD_BUTTON_X, NEWWORLD_DEATH_Y, NEWWORLD_BUTTON_W, NEWWORLD_BUTTON_H))
        return NEWWORLD_DEATH;
    if (on_box(x, y, NEWWORLD_BUTTON_X, NEWWORLD_PLAY_Y, NEWWORLD_BUTTON_W, NEWWORLD_BUTTON_H))
        return NEWWORLD_PLAY;
    return NEWWORLD_NONE;
}

static void rect(unsigned char *buf, int w, int h, int x0, int y0, int rw, int rh,
                 unsigned char r, unsigned char g, unsigned char b)
{
    int x, y;

    for (y = y0; y < y0 + rh; y++)
        for (x = x0; x < x0 + rw; x++)
            fb_put_bgr8(buf, w, h, x, y, r, g, b);
}

/* text with its middle column at x (whole screen width: x = w / 2). */
static void centred(unsigned char *buf, int w, int h, int x, int y, const char *text, int scale,
                    unsigned char r, unsigned char g, unsigned char b)
{
    font_draw_bgr8(buf, w, h, x - font_text_width(text, scale) / 2, y, text, scale, r, g, b);
}

/* A box at (x0, y0), its words in white in the middle of it. */
static void box(unsigned char *buf, int w, int h, int x0, int y0, int bw, int bh, const char *text,
                unsigned char r, unsigned char g, unsigned char b)
{
    rect(buf, w, h, x0, y0, bw, bh, r, g, b);
    centred(buf, w, h, x0 + bw / 2, y0 + (bh - FONT_H * TEXT_SCALE) / 2, text, TEXT_SCALE, 255,
            255, 255);
}

/* A grey button the full width, from row top. */
static void wide(unsigned char *buf, int w, int h, int top, const char *text)
{
    box(buf, w, h, NEWWORLD_BUTTON_X, top, NEWWORLD_BUTTON_W, NEWWORLD_BUTTON_H, text,
        NEWWORLD_BUTTON_R, NEWWORLD_BUTTON_G, NEWWORLD_BUTTON_B);
}

void newworld_draw_bgr8(unsigned char *buf, int w, int h, uint32_t seed, const GameRules *rules,
                        bool back)
{
    char text[SEED_TEXT_SIZE];
    char line[40];

    fb_fill_bgr8(buf, w * h, NEWWORLD_BG_R, NEWWORLD_BG_G, NEWWORLD_BG_B);
    if (back)
        box(buf, w, h, NEWWORLD_BACK_X, NEWWORLD_BACK_Y, NEWWORLD_BACK_W, NEWWORLD_BACK_H,
            "B  BACK", NEWWORLD_BUTTON_R, NEWWORLD_BUTTON_G, NEWWORLD_BUTTON_B);
    if (rules->mode == GAMEMODE_SURVIVAL) { /* MECH-1/27 */
        char code[4];

        snprintf(line, sizeof line, "UP  DIFFICULTY  %s", mech_diff_word(mech_diff()));
        rect(buf, w, h, NEWWORLD_DIFF_X, NEWWORLD_MECH_Y, NEWWORLD_DIFF_W, NEWWORLD_MECH_H,
             NEWWORLD_BUTTON_R, NEWWORLD_BUTTON_G, NEWWORLD_BUTTON_B);
        centred(buf, w, h, NEWWORLD_DIFF_X + NEWWORLD_DIFF_W / 2, NEWWORLD_MECH_Y + 8, line, 1, 255, 255, 255);
        mech_rules_code(code);
        snprintf(line, sizeof line, "RULES  %s", code);
        rect(buf, w, h, NEWWORLD_RULES_X, NEWWORLD_MECH_Y, NEWWORLD_RULES_W, NEWWORLD_MECH_H,
             NEWWORLD_BUTTON_R, NEWWORLD_BUTTON_G, NEWWORLD_BUTTON_B);
        centred(buf, w, h, NEWWORLD_RULES_X + NEWWORLD_RULES_W / 2, NEWWORLD_MECH_Y + 8, line, 1, 255, 255, 255);
    }
    centred(buf, w, h, w / 2, NEWWORLD_TITLE_Y, "NEW WORLD", TITLE_SCALE, 255, 255, 255);
    centred(buf, w, h, w / 2, NEWWORLD_LABEL_Y, "SEED", TEXT_SCALE, NEWWORLD_GREY, NEWWORLD_GREY,
            NEWWORLD_GREY);
    seed_to_text(seed, text);
    centred(buf, w, h, w / 2, NEWWORLD_SEED_Y, text, TEXT_SCALE, SETTINGS_GOLD_R, SETTINGS_GOLD_G,
            SETTINGS_GOLD_B);
    box(buf, w, h, NEWWORLD_BUTTON_X, NEWWORLD_RANDOM_Y, NEWWORLD_HALF_W, NEWWORLD_BUTTON_H,
        "X  RANDOM", NEWWORLD_BUTTON_R, NEWWORLD_BUTTON_G, NEWWORLD_BUTTON_B);
    box(buf, w, h, NEWWORLD_TYPE_X, NEWWORLD_TYPE_Y, NEWWORLD_HALF_W, NEWWORLD_BUTTON_H,
        "Y  TYPE", NEWWORLD_BUTTON_R, NEWWORLD_BUTTON_G, NEWWORLD_BUTTON_B);
    snprintf(line, sizeof line, "L  MODE  %s", gamemode_word(rules->mode));
    wide(buf, w, h, NEWWORLD_MODE_Y, line);
    if (rules->mode == GAMEMODE_SURVIVAL) {
        snprintf(line, sizeof line, "R  DEATH  %s", death_word(rules->death));
        wide(buf, w, h, NEWWORLD_DEATH_Y, line);
    } else {
        centred(buf, w, h, w / 2, NEWWORLD_DEATH_Y + (NEWWORLD_BUTTON_H - FONT_H * TEXT_SCALE) / 2,
                NEWWORLD_CREATIVE_NOTE, TEXT_SCALE, NEWWORLD_GREY, NEWWORLD_GREY, NEWWORLD_GREY);
    }
    box(buf, w, h, NEWWORLD_BUTTON_X, NEWWORLD_PLAY_Y, NEWWORLD_BUTTON_W, NEWWORLD_BUTTON_H,
        "A  PLAY", NEWWORLD_PLAY_R, NEWWORLD_PLAY_G, NEWWORLD_PLAY_B);
}
