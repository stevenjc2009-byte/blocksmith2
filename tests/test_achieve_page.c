#include <string.h>

#include "achieve.h"
#include "achieve_draw.h"
#include "font.h"
#include "framebuffer.h"
#include "keymap.h"
#include "settings.h"
#include "test.h"

/* Row 7-07: the achievements' page, the stats page turned over (R or a
 * tap on its title, and back; B or a tap below shuts it; it opens on the
 * stats each time), drawn bright for what is earned and dim for the rest
 * with "N OF 24" in its title; and the banner on the top screen while one
 * shows, nothing drawn otherwise. */

#define BW 320
#define BH 240
#define TW 400 /* the top screen */

static unsigned char s_pic[BW * BH * 3];
static unsigned char s_ref[BW * BH * 3];
static unsigned char s_top[TW * BH * 3];
static unsigned char s_top_ref[TW * BH * 3];

static void test_turn_over(void)
{
    Settings s;
    Stats st;

    settings_init(&s);
    stats_init(&st);
    s.stats = &st;
    CHECK_EQ_INT(s.goals, 0);
    settings_toggle(&s);
    s.row = SETTINGS_STATS;
    settings_press(&s);
    CHECK_EQ_INT(s.stats_page && !s.goals, 1);
    /* R turns it over: stats, more stats, achievements, more achievements,
     * and round; nothing else changes. */
    CHECK_EQ_INT(settings_key(&s, KEYMAP_BIT_R), 0);
    CHECK_EQ_INT(s.stats_page && !s.goals && s.more, 1);
    CHECK_EQ_INT(settings_key(&s, KEYMAP_BIT_R), 0);
    CHECK_EQ_INT(s.stats_page && s.goals && !s.more, 1);
    CHECK_EQ_INT(settings_key(&s, KEYMAP_BIT_R), 0);
    CHECK_EQ_INT(s.stats_page && s.goals && s.more, 1);
    CHECK_EQ_INT(settings_key(&s, KEYMAP_BIT_R), 0);
    CHECK_EQ_INT(s.stats_page && !s.goals && !s.more, 1);
    CHECK_EQ_INT(settings_key(&s, KEYMAP_BIT_L | KEYMAP_BIT_A), 0);
    CHECK_EQ_INT(s.stats_page && !s.goals && !s.more, 1);
    settings_key(&s, KEYMAP_BIT_R);
    settings_key(&s, KEYMAP_BIT_R);
    CHECK_EQ_INT(s.goals && !s.more, 1);
    /* B shuts it from either side; it opens on the stats again. */
    CHECK_EQ_INT(settings_key(&s, KEYMAP_BIT_B), 0);
    CHECK_EQ_INT(s.stats_page, 0);
    CHECK_EQ_INT(s.open && s.row == SETTINGS_STATS, 1);
    settings_press(&s);
    CHECK_EQ_INT(s.stats_page && !s.goals, 1);
    /* A tap on the title turns it over, a tap below shuts it. */
    CHECK_EQ_INT(settings_touch(&s, BW / 2, SETTINGS_TITLE_Y + 4), 0);
    CHECK_EQ_INT(s.stats_page && !s.goals && s.more, 1);
    CHECK_EQ_INT(settings_touch(&s, 5, SETTINGS_STATS_Y0 - 1), 0);
    CHECK_EQ_INT(s.stats_page && s.goals && !s.more, 1);
    CHECK_EQ_INT(s.goals && !s.more, 1);
    CHECK_EQ_INT(settings_touch(&s, BW / 2, SETTINGS_STATS_Y0), 0);
    CHECK_EQ_INT(s.stats_page, 0);
    CHECK_EQ_INT(s.music == SETTINGS_VOLUME_MAX && s.view == STREAM_VIEW_DEFAULT, 1);
    /* SELECT shuts it all; the stats page next opens on the stats. */
    settings_press(&s);
    settings_key(&s, KEYMAP_BIT_R);
    settings_key(&s, KEYMAP_BIT_R);
    settings_key(&s, KEYMAP_BIT_R);
    CHECK_EQ_INT(s.goals && s.more, 1);
    settings_toggle(&s);
    CHECK_EQ_INT(s.open || s.stats_page || s.goals || s.more, 0);
    settings_toggle(&s);
    s.row = SETTINGS_STATS;
    settings_press(&s);
    CHECK_EQ_INT(s.stats_page && !s.goals, 1);
}

/* The page as it should be, by the font and the colours alone. */
static void reference(const Achieve *a, bool more)
{
    const unsigned char gold[3] = { SETTINGS_GOLD_R, SETTINGS_GOLD_G, SETTINGS_GOLD_B };
    char title[32];
    const char *hint = more ? "R STATS  B BACK" : "R MORE  B BACK";
    int g, x, y, first = more ? ACHIEVE_PER_PAGE : 0;

    fb_fill_bgr8(s_ref, BW * BH, SETTINGS_BG_R, SETTINGS_BG_G, SETTINGS_BG_B);
    if (a == NULL) {
        strcpy(title, "ACHIEVEMENTS");
        font_draw_bgr8(s_ref, BW, BH, BW / 2 - font_text_width("NO WORLD OPEN", 2) / 2,
                       SETTINGS_STATS_NONE_Y, "NO WORLD OPEN", 2, 255, 255, 255);
    } else {
        char n[ACHIEVE_TEXT];

        achieve_count_text(a, n);
        strcpy(title, "ACHIEVEMENTS ");
        strcat(title, n);
        for (g = first; g < ACHIEVE_COUNT && g < first + ACHIEVE_PER_PAGE; g++) {
            int ty = 28 + 10 * (g - first) + 1;

            if (achieve_has(a, g)) {
                for (y = ty + 1; y < ty + 6; y++)
                    for (x = 6; x < 11; x++)
                        fb_put_bgr8(s_ref, BW, BH, x, y, gold[0], gold[1], gold[2]);
                font_draw_bgr8(s_ref, BW, BH, 14, ty, achieve_name(g), 1, gold[0], gold[1],
                               gold[2]);
                font_draw_bgr8(s_ref, BW, BH, 130, ty, achieve_how(g), 1, 255, 255, 255);
            } else {
                font_draw_bgr8(s_ref, BW, BH, 14, ty, achieve_name(g), 1, 96, 96, 96);
                font_draw_bgr8(s_ref, BW, BH, 130, ty, achieve_how(g), 1, 96, 96, 96);
            }
        }
        if (!a->on)
            font_draw_bgr8(s_ref, BW, BH, BW / 2 - font_text_width("CREATIVE WORLDS EARN NONE", 1) / 2,
                           208, "CREATIVE WORLDS EARN NONE", 1, 150, 150, 150);
    }
    font_draw_bgr8(s_ref, BW, BH, BW / 2 - font_text_width(title, 2) / 2, SETTINGS_TITLE_Y, title,
                   2, 255, 255, 255);
    font_draw_bgr8(s_ref, BW, BH, BW / 2 - font_text_width(hint, 2) / 2, SETTINGS_HINT_Y, hint, 2,
                   150, 150, 150);
}

static void test_page(void)
{
    Settings s;
    Stats st;
    Achieve *a = achieve_live();

    settings_init(&s);
    stats_init(&st);
    s.stats = &st;
    s.open = s.stats_page = s.goals = true;
    s.row = SETTINGS_STATS;
    /* Two earned in a survival world. */
    achieve_init(a);
    a->on = true;
    achieve_earn(a, ACHIEVE_TABLE);
    achieve_earn(a, ACHIEVE_DIG);
    settings_draw_bgr8(s_pic, BW, BH, &s);
    reference(a, false);
    CHECK_EQ_INT(memcmp(s_pic, s_ref, sizeof s_pic), 0);
    /* The page at last row's foot, under the hint: nothing past the screen. */
    CHECK_EQ_INT(28 + 10 * ACHIEVE_PER_PAGE <= 208 && 208 + FONT_H < SETTINGS_HINT_Y, 1);
    CHECK_EQ_INT(2 * ACHIEVE_PER_PAGE >= ACHIEVE_COUNT, 1); /* two pages hold every goal */
    /* The second page, drawn the same way. */
    s.more = true;
    settings_draw_bgr8(s_pic, BW, BH, &s);
    reference(a, true);
    CHECK_EQ_INT(memcmp(s_pic, s_ref, sizeof s_pic), 0);
    s.more = false;
    settings_draw_bgr8(s_pic, BW, BH, &s);
    reference(a, false);
    /* None earned, in a creative world: all dim, and the note. */
    achieve_init(a);
    settings_draw_bgr8(s_pic, BW, BH, &s);
    reference(a, false);
    CHECK_EQ_INT(memcmp(s_pic, s_ref, sizeof s_pic), 0);
    /* Every one earned. */
    a->on = true;
    a->earned = ACHIEVE_ALL;
    settings_draw_bgr8(s_pic, BW, BH, &s);
    reference(a, false);
    CHECK_EQ_INT(memcmp(s_pic, s_ref, sizeof s_pic), 0);
    /* No world open. */
    s.stats = NULL;
    settings_draw_bgr8(s_pic, BW, BH, &s);
    reference(NULL, false);
    CHECK_EQ_INT(memcmp(s_pic, s_ref, sizeof s_pic), 0);
    /* Turned back: the stats page, not this one. */
    s.stats = &st;
    s.goals = false;
    settings_draw_bgr8(s_pic, BW, BH, &s);
    reference(a, false);
    CHECK_EQ_INT(memcmp(s_pic, s_ref, sizeof s_pic) != 0, 1);
    achieve_init(a);
}

/* The top screen as it should be with goal g's banner over a grey frame. */
static void banner_reference(int g)
{
    const char *name = achieve_name(g);
    int tw = font_text_width(name, 2), x, y, bw, bh, x0;

    memset(s_top_ref, 77, sizeof s_top_ref);
    if (tw < font_text_width("ACHIEVEMENT", 2))
        tw = font_text_width("ACHIEVEMENT", 2);
    bw = tw + 20;
    bh = 2 * 14 + 4 + 20;
    x0 = (TW - bw) / 2;
    for (y = 6; y < 6 + bh; y++)
        for (x = x0; x < x0 + bw; x++) {
            bool edge = y == 6 || y == 6 + bh - 1 || x == x0 || x == x0 + bw - 1;

            if (edge)
                fb_put_bgr8(s_top_ref, TW, BH, x, y, SETTINGS_GOLD_R, SETTINGS_GOLD_G,
                            SETTINGS_GOLD_B);
            else
                fb_put_bgr8(s_top_ref, TW, BH, x, y, SETTINGS_BG_R, SETTINGS_BG_G, SETTINGS_BG_B);
        }
    font_draw_bgr8(s_top_ref, TW, BH, TW / 2 - font_text_width("ACHIEVEMENT", 2) / 2, 16,
                   "ACHIEVEMENT", 2, SETTINGS_GOLD_R, SETTINGS_GOLD_G, SETTINGS_GOLD_B);
    font_draw_bgr8(s_top_ref, TW, BH, TW / 2 - font_text_width(name, 2) / 2, 16 + 14 + 4, name, 2, 255, 255, 255);
}

static void test_banner(void)
{
    Achieve a;
    Stats st;
    AchieveFrame f = { true, true, 0.2f, -1 };

    /* None showing: the frame is left as it is. */
    achieve_init(&a);
    memset(s_top, 77, sizeof s_top);
    achieve_banner_draw_bgr8(s_top, TW, BH, &a);
    memset(s_top_ref, 77, sizeof s_top_ref);
    CHECK_EQ_INT(memcmp(s_top, s_top_ref, sizeof s_top), 0);
    /* The longest name, then one shorter than the word over it. */
    stats_init(&st);
    a.on = true;
    achieve_earn(&a, ACHIEVE_STONE_PICK);
    achieve_step(&a, &st, &f, 0.1f);
    CHECK_EQ_INT(a.banner, ACHIEVE_STONE_PICK);
    memset(s_top, 77, sizeof s_top);
    achieve_banner_draw_bgr8(s_top, TW, BH, &a);
    banner_reference(ACHIEVE_STONE_PICK);
    CHECK_EQ_INT(memcmp(s_top, s_top_ref, sizeof s_top), 0);
    a.banner = ACHIEVE_SIGN; /* "SIGN HERE": narrower than "ACHIEVEMENT" */
    memset(s_top, 77, sizeof s_top);
    achieve_banner_draw_bgr8(s_top, TW, BH, &a);
    banner_reference(ACHIEVE_SIGN);
    CHECK_EQ_INT(memcmp(s_top, s_top_ref, sizeof s_top), 0);
}

void test_achieve_page(void)
{
    test_turn_over();
    test_page();
    test_banner();
}
