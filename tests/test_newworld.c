#include <string.h>

#include "font.h"
#include "framebuffer.h"
#include "gamemode.h"
#include "newworld.h"
#include "seed.h"
#include "test.h"

/* Row 2-03: the new-world screen, its seed and its buttons; row 2-05: its
 * BACK button, shown when reached from the world list; row 5-01: its game
 * mode and death rule buttons. */

#define BW 320
#define BH 240
#define GUARD 64
#define NBOX 5
#define DEATH_BOX 3 /* k_boxes' DEATH */

static unsigned char s_pic[BW * BH * 3 + GUARD];
static unsigned char s_ref[BW * BH * 3];

typedef struct {
    int x, y, w, h;
    NewWorldButton b;
} ScreenRect;

/* The buttons as a survival world shows them; creative leaves DEATH out. */
static const ScreenRect k_boxes[NBOX] = {
    { NEWWORLD_BUTTON_X, NEWWORLD_RANDOM_Y, NEWWORLD_HALF_W, NEWWORLD_BUTTON_H, NEWWORLD_RANDOM },
    { NEWWORLD_TYPE_X, NEWWORLD_TYPE_Y, NEWWORLD_HALF_W, NEWWORLD_BUTTON_H, NEWWORLD_TYPE },
    { NEWWORLD_BUTTON_X, NEWWORLD_MODE_Y, NEWWORLD_BUTTON_W, NEWWORLD_BUTTON_H, NEWWORLD_MODE },
    { NEWWORLD_BUTTON_X, NEWWORLD_DEATH_Y, NEWWORLD_BUTTON_W, NEWWORLD_BUTTON_H, NEWWORLD_DEATH },
    { NEWWORLD_BUTTON_X, NEWWORLD_PLAY_Y, NEWWORLD_BUTTON_W, NEWWORLD_BUTTON_H, NEWWORLD_PLAY },
};

/* The words on each rule's button, written out here so a wrong word in
 * gamemode.c shows. */
static const char *const k_mode_text[GAMEMODE_COUNT] = { "L  MODE  SURVIVAL", "L  MODE  CREATIVE" };
static const char *const k_death_text[DEATH_COUNT] = { "R  DEATH  NORMAL", "R  DEATH  KEEP ITEMS",
                                                       "R  DEATH  ONE CHANCE" };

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

static int in_box(const ScreenRect *k, int x, int y)
{
    return x >= k->x && x < k->x + k->w && y >= k->y && y < k->y + k->h;
}

static GameRules rules(GameMode m, DeathRule d)
{
    GameRules r;

    r.mode = m;
    r.death = d;
    return r;
}

/* The rows y0..y1-1 between columns x0..x1-1 of the picture match text
 * drawn by the font alone from row ty, its middle column on mid, on colour
 * (br, bg, bb)?
 * The pixels that differ; *lit the text's own pixels so empty text cannot
 * pass. */
static int text_wrong(int x0, int x1, int y0, int y1, int ty, int mid, const char *text, int scale,
                      int r, int g, int b, int br, int bg, int bb, int *lit)
{
    int x, y, wrong = 0;

    fb_fill_bgr8(s_ref, BW * BH, (unsigned char)br, (unsigned char)bg, (unsigned char)bb);
    font_draw_bgr8(s_ref, BW, BH, mid - font_text_width(text, scale) / 2, ty, text, scale,
                   (unsigned char)r, (unsigned char)g, (unsigned char)b);
    *lit = 0;
    for (y = y0; y < y1; y++)
        for (x = x0; x < x1; x++) {
            *lit += is_rgb(at(s_ref, x, y), r, g, b);
            wrong += memcmp(at(s_pic, x, y), at(s_ref, x, y), 3) != 0;
        }
    return wrong;
}

/* One box at (x0, y0), bw x bh: filled with its colour (bar its words), its
 * words white and centred, and the background one pixel round it. */
static void check_box(int x0, int y0, int bw, int bh, const char *text, int r, int g, int b,
                      int min_lit)
{
    int lit, x, y, edge_bg = 0, edge_n = 0;
    int ty = y0 + (bh - FONT_H * 2) / 2;

    CHECK_EQ_INT(text_wrong(x0, x0 + bw, y0, y0 + bh, ty, x0 + bw / 2, text, 2, 255, 255, 255, r,
                            g, b, &lit), 0);
    CHECK_EQ_INT(lit > min_lit, 1);
    /* The words sit in the middle rows: above and below them, fill only;
     * and they fit across the box with room either side. */
    CHECK_EQ_INT(ty - y0 >= 4 && y0 + bh - (ty + FONT_H * 2) >= 4, 1);
    CHECK_EQ_INT(font_text_width(text, 2) + 8 <= bw, 1);
    for (x = x0 - 1; x <= x0 + bw; x++) {
        edge_n += 2;
        edge_bg += is_rgb(at(s_pic, x, y0 - 1), NEWWORLD_BG_R, NEWWORLD_BG_G, NEWWORLD_BG_B);
        edge_bg += is_rgb(at(s_pic, x, y0 + bh), NEWWORLD_BG_R, NEWWORLD_BG_G, NEWWORLD_BG_B);
    }
    for (y = y0; y < y0 + bh; y++) {
        edge_n += 2;
        edge_bg += is_rgb(at(s_pic, x0 - 1, y), NEWWORLD_BG_R, NEWWORLD_BG_G, NEWWORLD_BG_B);
        edge_bg += is_rgb(at(s_pic, x0 + bw, y), NEWWORLD_BG_R, NEWWORLD_BG_G, NEWWORLD_BG_B);
    }
    CHECK_EQ_INT(edge_bg, edge_n);
}

static void check_button(int i, const char *text)
{
    const ScreenRect *k = &k_boxes[i];

    if (k->b == NEWWORLD_PLAY)
        check_box(k->x, k->y, k->w, k->h, text, NEWWORLD_PLAY_R, NEWWORLD_PLAY_G, NEWWORLD_PLAY_B,
                  100);
    else
        check_box(k->x, k->y, k->w, k->h, text, NEWWORLD_BUTTON_R, NEWWORLD_BUTTON_G,
                  NEWWORLD_BUTTON_B, 100);
}

/* The creative note's rows. */
static int note_top(void)
{
    return NEWWORLD_DEATH_Y + (NEWWORLD_BUTTON_H - FONT_H * 2) / 2;
}

/* The whole screen drawn for one seed and set of rules; back: reached from
 * the world list (BACK in the top-right corner). */
static void check_drawn(uint32_t seed, GameRules r, bool back)
{
    char text[SEED_TEXT_SIZE];
    int lit, n, guard_ok = 1, x, y, bg_rows = 0;
    int creative = r.mode == GAMEMODE_CREATIVE;

    memset(s_pic, 0x77, sizeof s_pic);
    memset(s_pic + BW * BH * 3, 0xA5, GUARD);
    newworld_draw_bgr8(s_pic, BW, BH, seed, &r, back);
    for (n = 0; n < GUARD; n++)
        guard_ok &= s_pic[BW * BH * 3 + n] == 0xA5;
    CHECK_EQ_INT(guard_ok, 1);

    /* The words, each exactly the font's letters, centred on the screen. */
    CHECK_EQ_INT(text_wrong(0, BW, NEWWORLD_TITLE_Y, NEWWORLD_TITLE_Y + FONT_H * 3,
                            NEWWORLD_TITLE_Y, BW / 2, "NEW WORLD", 3, 255, 255, 255,
                            NEWWORLD_BG_R, NEWWORLD_BG_G, NEWWORLD_BG_B, &lit), 0);
    CHECK_EQ_INT(lit > 100, 1);
    CHECK_EQ_INT(text_wrong(0, BW, NEWWORLD_LABEL_Y, NEWWORLD_LABEL_Y + FONT_H * 2,
                            NEWWORLD_LABEL_Y, BW / 2, "SEED", 2, NEWWORLD_GREY, NEWWORLD_GREY,
                            NEWWORLD_GREY, NEWWORLD_BG_R, NEWWORLD_BG_G, NEWWORLD_BG_B, &lit), 0);
    CHECK_EQ_INT(lit > 40, 1);
    seed_to_text(seed, text);
    CHECK_EQ_INT(text_wrong(0, BW, NEWWORLD_SEED_Y, NEWWORLD_SEED_Y + FONT_H * 2, NEWWORLD_SEED_Y,
                            BW / 2, text, 2, SETTINGS_GOLD_R, SETTINGS_GOLD_G, SETTINGS_GOLD_B,
                            NEWWORLD_BG_R, NEWWORLD_BG_G, NEWWORLD_BG_B, &lit), 0);
    CHECK_EQ_INT(lit >= 8, 1);

    check_button(0, "X  RANDOM");
    check_button(1, "Y  TYPE");
    check_button(2, k_mode_text[r.mode]);
    if (creative) {
        /* No DEATH button: the grey note, centred, on the background. */
        CHECK_EQ_INT(text_wrong(0, BW, NEWWORLD_DEATH_Y - 1, NEWWORLD_DEATH_Y + NEWWORLD_BUTTON_H + 1,
                                note_top(), BW / 2, NEWWORLD_CREATIVE_NOTE, 2, NEWWORLD_GREY,
                                NEWWORLD_GREY, NEWWORLD_GREY, NEWWORLD_BG_R, NEWWORLD_BG_G,
                                NEWWORLD_BG_B, &lit), 0);
        CHECK_EQ_INT(lit > 100, 1);
        CHECK_EQ_INT(font_text_width(NEWWORLD_CREATIVE_NOTE, 2) + 8 <= NEWWORLD_BUTTON_W, 1);
    } else {
        check_button(DEATH_BOX, k_death_text[r.death]);
    }
    check_button(4, "A  PLAY");
    if (back)
        check_box(NEWWORLD_BACK_X, NEWWORLD_BACK_Y, NEWWORLD_BACK_W, NEWWORLD_BACK_H, "B  BACK",
                  NEWWORLD_BUTTON_R, NEWWORLD_BUTTON_G, NEWWORLD_BUTTON_B, 60);

    /* Background everywhere else: above the title, between the lines, the
     * gaps round the buttons, and the corner BACK takes when it is not
     * shown. */
    for (y = 0; y < BH; y++) {
        int row_bg = 1;
        int in_words = (y >= NEWWORLD_TITLE_Y && y < NEWWORLD_TITLE_Y + FONT_H * 3) ||
                       (y >= NEWWORLD_LABEL_Y && y < NEWWORLD_LABEL_Y + FONT_H * 2) ||
                       (y >= NEWWORLD_SEED_Y && y < NEWWORLD_SEED_Y + FONT_H * 2) ||
                       (creative && y >= note_top() && y < note_top() + FONT_H * 2);

        for (x = 0; x < BW; x++) {
            int in_button = newworld_button_at(x, y, back, r.mode) != NEWWORLD_NONE;

            if (in_button || in_words)
                continue;
            row_bg &= is_rgb(at(s_pic, x, y), NEWWORLD_BG_R, NEWWORLD_BG_G, NEWWORLD_BG_B);
        }
        bg_rows += row_bg;
    }
    CHECK_EQ_INT(bg_rows, BH);
}

/* Draw a, then b: the pixels that differ inside box k (or anywhere, k
 * NULL), and outside it. */
static void diff(GameRules a, GameRules b, const ScreenRect *k, int *inside, int *outside)
{
    int x, y;

    newworld_draw_bgr8(s_pic, BW, BH, 2026, &a, false);
    memcpy(s_ref, s_pic, BW * BH * 3);
    newworld_draw_bgr8(s_pic, BW, BH, 2026, &b, false);
    *inside = *outside = 0;
    for (y = 0; y < BH; y++)
        for (x = 0; x < BW; x++) {
            int differs = memcmp(at(s_ref, x, y), at(s_pic, x, y), 3) != 0;

            if (k == NULL || in_box(k, x, y))
                *inside += differs;
            else
                *outside += differs;
        }
}

static void test_draw(void)
{
    char a[SEED_TEXT_SIZE], b[SEED_TEXT_SIZE];
    GameRules sn = rules(GAMEMODE_SURVIVAL, DEATH_NORMAL);
    ScreenRect death_row = k_boxes[DEATH_BOX];
    /* MECH-1/27: a survival world's two small boxes (difficulty, rules) are not drawn in creative. */
    ScreenRect mech_row = { NEWWORLD_DIFF_X, NEWWORLD_MECH_Y,
                            NEWWORLD_RULES_X + NEWWORLD_RULES_W - NEWWORLD_DIFF_X, NEWWORLD_MECH_H,
                            NEWWORLD_DIFF };
    int m, d, x, y, in, out, outside_same = 1, inside_diff = 0;

    check_drawn(2026, sn, false);
    check_drawn(0, sn, false);
    check_drawn(0x80000000u, sn, false); /* "-2147483648", the longest */
    check_drawn(0x7FFFFFFFu, sn, false);
    check_drawn(seed_random(77), sn, false);
    check_drawn(2026, sn, true);
    check_drawn(0x80000000u, sn, true);
    for (m = 0; m < GAMEMODE_COUNT; m++)
        for (d = 0; d < DEATH_COUNT; d++) {
            check_drawn(2026, rules((GameMode)m, (DeathRule)d), false);
            check_drawn(77, rules((GameMode)m, (DeathRule)d), true);
        }
    /* BACK changes the BACK box and nothing else. */
    newworld_draw_bgr8(s_pic, BW, BH, 2026, &sn, true);
    memcpy(s_ref, s_pic, BW * BH * 3);
    newworld_draw_bgr8(s_pic, BW, BH, 2026, &sn, false);
    for (y = 0; y < BH; y++)
        for (x = 0; x < BW; x++) {
            int same = memcmp(at(s_ref, x, y), at(s_pic, x, y), 3) == 0;

            if (newworld_button_at(x, y, true, GAMEMODE_SURVIVAL) == NEWWORLD_BACK)
                inside_diff += !same;
            else
                outside_same &= same;
        }
    CHECK_EQ_INT(outside_same, 1);
    CHECK_EQ_INT(inside_diff, NEWWORLD_BACK_W * NEWWORLD_BACK_H);
    /* Another death rule changes the DEATH button's words alone. */
    diff(sn, rules(GAMEMODE_SURVIVAL, DEATH_KEEP_ITEMS), &k_boxes[DEATH_BOX], &in, &out);
    CHECK_EQ_INT(in > 0 && out == 0, 1);
    diff(rules(GAMEMODE_SURVIVAL, DEATH_KEEP_ITEMS), rules(GAMEMODE_SURVIVAL, DEATH_ONE_CHANCE),
         &k_boxes[DEATH_BOX], &in, &out);
    CHECK_EQ_INT(in > 0 && out == 0, 1);
    /* Creative changes MODE's words and DEATH's row, nothing else... */
    death_row.x = 0;
    death_row.w = BW;
    death_row.y -= 1;
    death_row.h += 2;
    diff(sn, rules(GAMEMODE_CREATIVE, DEATH_NORMAL), &k_boxes[2], &in, &out);
    CHECK_EQ_INT(in > 0, 1);
    diff(sn, rules(GAMEMODE_CREATIVE, DEATH_NORMAL), &death_row, &in, &out);
    CHECK_EQ_INT(in > 0, 1);
    {
        int outside_both = 0;

        newworld_draw_bgr8(s_pic, BW, BH, 2026, &sn, false);
        memcpy(s_ref, s_pic, BW * BH * 3);
        {
            GameRules c = rules(GAMEMODE_CREATIVE, DEATH_NORMAL);

            newworld_draw_bgr8(s_pic, BW, BH, 2026, &c, false);
        }
        for (y = 0; y < BH; y++)
            for (x = 0; x < BW; x++)
                if (!in_box(&k_boxes[2], x, y) && !in_box(&death_row, x, y) && !in_box(&mech_row, x, y))
                    outside_both += memcmp(at(s_ref, x, y), at(s_pic, x, y), 3) != 0;
        CHECK_EQ_INT(outside_both, 0);
    }
    /* ...and a creative world looks the same whatever death rule it
     * carries (none is asked). */
    diff(rules(GAMEMODE_CREATIVE, DEATH_NORMAL), rules(GAMEMODE_CREATIVE, DEATH_ONE_CHANCE), NULL,
         &in, &out);
    CHECK_EQ_INT(in, 0);
    /* Two seeds, two pictures: the seed line is what changes. */
    newworld_draw_bgr8(s_pic, BW, BH, 2026, &sn, false);
    memcpy(s_ref, s_pic, BW * BH * 3);
    newworld_draw_bgr8(s_pic, BW, BH, 2027, &sn, false);
    CHECK_EQ_INT(memcmp(s_ref, s_pic, BW * BH * 3) != 0, 1);
    seed_to_text(2026, a);
    seed_to_text(2027, b);
    CHECK_EQ_INT(strcmp(a, b) != 0, 1);
    /* The longest seed fits on the screen with room either side. */
    seed_to_text(0x80000000u, a);
    CHECK_EQ_INT(font_text_width(a, 2) < BW - 40, 1);
}

void test_newworld(void)
{
    test_newworld_at();
    test_draw();
}
