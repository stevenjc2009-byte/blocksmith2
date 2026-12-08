#include <string.h>

#include "font.h"
#include "framebuffer.h"
#include "settings.h"
#include "test.h"

/* Row 7-06: the settings screen's eighth row, STATS (rows 7-12 and 7-13
 * put NEW 3DS SPEED before CONTROLS and TEXTURES after STATS, rows 18 high
 * so all ten fit above the hint), and the page it opens: A or a tap on the
 * row opens it, B or a tap below its title shuts it (R or a tap on the title
 * turns it over to the achievements, row 7-07), nothing else happens while it
 * is up, SELECT shuts it with the screen; it shows each stat's name on the
 * left and its value ending at SETTINGS_STATS_VALUE_X, or NO WORLD OPEN
 * with no world's stats. */

#define BW 320
#define BH 240
#define ROW_TOP(r) (SETTINGS_ROW_Y0 + (r) * SETTINGS_ROW_H)

static unsigned char s_pic[BW * BH * 3];
static unsigned char s_ref[BW * BH * 3];

static void test_row(void)
{
    Settings s;

    CHECK_EQ_INT(SETTINGS_ROWS, 12); /* NEW 3DS SPEED (7-13), TEXTURES (7-12), CHARACTER (7-09), OVERLAP (OPT-3) */
    CHECK_EQ_INT(SETTINGS_STATS, SETTINGS_CONTROLS + 1); /* after CONTROLS */
    CHECK_EQ_INT(SETTINGS_TEXTURES, SETTINGS_STATS + 1); /* row 7-12, after STATS */
    CHECK_EQ_INT(SETTINGS_OUTFIT, SETTINGS_TEXTURES + 1); /* row 7-09, last */
    CHECK_EQ_INT(SETTINGS_ROW_H, 16); /* two blank rows between the words of neighbouring rows */
    /* STATS takes y 170 .. 185, TEXTURES 186 .. 201, CHARACTER 202 .. 217;
     * the hint starts at 222, clear of them. */
    CHECK_EQ_INT(ROW_TOP(SETTINGS_STATS), 170);
    CHECK_EQ_INT(settings_row_at(169), SETTINGS_CONTROLS);
    CHECK_EQ_INT(settings_row_at(170), SETTINGS_STATS);
    CHECK_EQ_INT(settings_row_at(185), SETTINGS_STATS);
    CHECK_EQ_INT(settings_row_at(186), SETTINGS_TEXTURES);
    CHECK_EQ_INT(settings_row_at(201), SETTINGS_TEXTURES);
    CHECK_EQ_INT(settings_row_at(202), SETTINGS_OUTFIT);
    CHECK_EQ_INT(settings_row_at(217), SETTINGS_OUTFIT);
    CHECK_EQ_INT(settings_row_at(218), -1);
    CHECK_EQ_INT(settings_row_at(SETTINGS_HINT_Y), -1);
    CHECK_EQ_INT(ROW_TOP(SETTINGS_ROWS) + 4 <= SETTINGS_HINT_Y && SETTINGS_HINT_Y + 14 <= BH, 1);
    CHECK_EQ_INT(settings_row_at(41), SETTINGS_VIEW);
    CHECK_EQ_INT(settings_row_at(42), SETTINGS_MUSIC);
    /* Its value is OPEN, like CONTROLS; it has nothing to step. */
    settings_init(&s);
    {
        char text[16];

        settings_value_text(&s, SETTINGS_STATS, text);
        CHECK_EQ_INT(strcmp(text, "OPEN"), 0);
    }
    s.row = SETTINGS_STATS;
    CHECK_EQ_INT(settings_step(&s, 1) || settings_step(&s, -1), 0);
    CHECK_EQ_INT(s.stats_page, 0);
    /* Down from STATS is TEXTURES, then CHARACTER, the list's last row:
     * moving down stops there (rows 7-12, 7-09). */
    s.row = SETTINGS_CONTROLS;
    settings_move(&s, 1);
    CHECK_EQ_INT(s.row, SETTINGS_STATS);
    settings_move(&s, 1);
    CHECK_EQ_INT(s.row, SETTINGS_TEXTURES);
    settings_move(&s, 1);
    CHECK_EQ_INT(s.row, SETTINGS_OUTFIT);
    settings_move(&s, 1);
    CHECK_EQ_INT(s.row, SETTINGS_OUTFIT);
}

static void test_open_close(void)
{
    Settings s;
    Stats st;
    int view;

    settings_init(&s);
    CHECK_EQ_INT(s.stats_page == false && s.stats == NULL, 1);
    stats_init(&st);
    s.stats = &st;
    s.open = true;
    /* A on another row leaves it shut. */
    s.row = SETTINGS_CONTROLS;
    settings_press(&s);
    CHECK_EQ_INT(s.stats_page, 0);
    s.controls = false;
    /* A on STATS opens it (no setting changes). */
    s.row = SETTINGS_STATS;
    CHECK_EQ_INT(settings_press(&s), 0);
    CHECK_EQ_INT(s.stats_page, 1);
    CHECK_EQ_INT(s.controls, 0);
    /* While it is up the list neither moves, steps nor presses, and other
     * buttons do nothing. */
    view = s.view;
    settings_move(&s, -3);
    CHECK_EQ_INT(s.row, SETTINGS_STATS);
    s.row = SETTINGS_VIEW;
    CHECK_EQ_INT(settings_step(&s, 1), 0);
    CHECK_EQ_INT(s.view, view);
    s.row = SETTINGS_FPS;
    CHECK_EQ_INT(settings_press(&s), 0);
    CHECK_EQ_INT(s.fps, 1);
    s.row = SETTINGS_STATS;
    CHECK_EQ_INT(settings_key(&s, KEYMAP_BIT_A | KEYMAP_BIT_DUP | KEYMAP_BIT_X), 0);
    CHECK_EQ_INT(s.stats_page && !s.controls && !s.waiting, 1);
    CHECK_EQ_INT(s.row, SETTINGS_STATS);
    /* B shuts it, back on the list with STATS still chosen. */
    CHECK_EQ_INT(settings_key(&s, KEYMAP_BIT_B), 0);
    CHECK_EQ_INT(s.stats_page, 0);
    CHECK_EQ_INT(s.open && !s.controls && s.row == SETTINGS_STATS, 1);
    /* A tap on its row opens it too; a tap anywhere then shuts it and
     * changes nothing under it (here, the music row's left arrow). */
    s.row = SETTINGS_VIEW;
    CHECK_EQ_INT(settings_touch(&s, SETTINGS_LABEL_X, ROW_TOP(SETTINGS_STATS) + 2), 0);
    CHECK_EQ_INT(s.stats_page && s.row == SETTINGS_STATS, 1);
    CHECK_EQ_INT(settings_touch(&s, SETTINGS_LESS_X + 2, ROW_TOP(SETTINGS_MUSIC) + 2), 0);
    CHECK_EQ_INT(s.stats_page, 0);
    CHECK_EQ_INT(s.music, SETTINGS_VOLUME_MAX);
    CHECK_EQ_INT(s.row, SETTINGS_STATS);
    /* A tap on its arrow-box places opens it as well (no arrows to step). */
    CHECK_EQ_INT(settings_touch(&s, SETTINGS_MORE_X + 4, ROW_TOP(SETTINGS_STATS) + 4), 0);
    CHECK_EQ_INT(s.stats_page, 1);
    /* SELECT shuts the screen and the page; it opens again on the list. */
    settings_toggle(&s);
    CHECK_EQ_INT(s.open || s.stats_page, 0);
    settings_toggle(&s);
    CHECK_EQ_INT(s.open && !s.stats_page, 1);
    /* The stats are only looked at. */
    CHECK_EQ_INT((int)st.n[STATS_TIME], 0);
}

/* The page as it should be: the background, the title, each name and
 * value (or NO WORLD OPEN), the hint, drawn by the font alone. */
static void reference(const Stats *st, bool more)
{
    char text[STATS_TEXT];
    const char *hint = more ? "R ACHIEVEMENTS  B BACK" : "R MORE  B BACK";
    int i, first = more ? SETTINGS_STATS_PER_PAGE : 0;

    fb_fill_bgr8(s_ref, BW * BH, SETTINGS_BG_R, SETTINGS_BG_G, SETTINGS_BG_B);
    font_draw_bgr8(s_ref, BW, BH, BW / 2 - font_text_width("STATS", 2) / 2, SETTINGS_TITLE_Y,
                   "STATS", 2, 255, 255, 255);
    for (i = first; st != NULL && i < STATS_COUNT && i < first + SETTINGS_STATS_PER_PAGE; i++) {
        int y = SETTINGS_STATS_Y0 + (i - first) * SETTINGS_STATS_H + 2;

        stats_value_text(st, i, text);
        font_draw_bgr8(s_ref, BW, BH, SETTINGS_LABEL_X, y, stats_name(i), 2, 200, 200, 200);
        font_draw_bgr8(s_ref, BW, BH, SETTINGS_STATS_VALUE_X - font_text_width(text, 2), y, text,
                       2, 255, 255, 255);
    }
    if (st == NULL)
        font_draw_bgr8(s_ref, BW, BH, BW / 2 - font_text_width("NO WORLD OPEN", 2) / 2,
                       SETTINGS_STATS_NONE_Y, "NO WORLD OPEN", 2, 255, 255, 255);
    font_draw_bgr8(s_ref, BW, BH, BW / 2 - font_text_width(hint, 2) / 2, SETTINGS_HINT_Y, hint, 2,
                   150, 150, 150); /* row 7-07, MECH-24 */
}

/* Lit pixels of colour (r, g, b) in screen rows y0..y1-1, columns x0..x1-1. */
static int lit(const unsigned char *buf, int x0, int y0, int x1, int y1, int r, int g, int b)
{
    int x, y, n = 0;

    for (y = y0; y < y1; y++)
        for (x = x0; x < x1; x++) {
            const unsigned char *p = &buf[(x * BH + (BH - 1 - y)) * 3];

            n += p[0] == b && p[1] == g && p[2] == r;
        }
    return n;
}

static void test_draw(void)
{
    Settings s;
    Stats st;
    int i, top;

    settings_init(&s);
    stats_init(&st);
    for (i = 0; i < STATS_COUNT; i++)
        st.n[i] = 111u * (uint32_t)(i + 1);
    st.n[STATS_TIME] = 3725;      /* 1H 02M */
    st.n[STATS_RODE] = 12345678;  /* 12345K */
    st.n[STATS_DEATHS] = UINT32_MAX; /* 4294M */
    s.stats = &st;
    s.open = true;
    s.stats_page = true;
    s.row = SETTINGS_STATS;
    settings_draw_bgr8(s_pic, BW, BH, &s);
    reference(&st, false);
    CHECK_EQ_INT(memcmp(s_pic, s_ref, sizeof s_pic), 0); /* every pixel */
    /* Each value ends at the right column: lit up to 309, nothing past it. */
    for (i = 0; i < SETTINGS_STATS_PER_PAGE; i++) {
        top = SETTINGS_STATS_Y0 + i * SETTINGS_STATS_H + 2;
        CHECK_EQ_INT(lit(s_pic, SETTINGS_STATS_VALUE_X - 2, top, SETTINGS_STATS_VALUE_X, top + 14,
                         255, 255, 255) > 0, 1);
        CHECK_EQ_INT(lit(s_pic, SETTINGS_STATS_VALUE_X, top, BW, top + 14, 255, 255, 255), 0);
        /* Names on the left in grey, their first letter from LABEL_X. */
        CHECK_EQ_INT(lit(s_pic, SETTINGS_LABEL_X, top, SETTINGS_LABEL_X + 12, top + 14, 200, 200,
                         200) > 0, 1);
        CHECK_EQ_INT(lit(s_pic, 0, top, SETTINGS_LABEL_X, top + 14, 200, 200, 200), 0);
    }
    /* The rows fit between the title and the hint. */
    top = SETTINGS_STATS_Y0 + (SETTINGS_STATS_PER_PAGE - 1) * SETTINGS_STATS_H + 2;
    CHECK_EQ_INT(top + FONT_H * 2 <= SETTINGS_HINT_Y, 1);
    CHECK_EQ_INT(2 * SETTINGS_STATS_PER_PAGE >= STATS_COUNT, 1); /* two pages hold every stat */
    /* The second page: the rest, each at its own row, its own hint. */
    st.n[STATS_DEEPEST] = 1222u; /* the glyph 1 leaves the last two columns blank */
    s.more = true;
    settings_draw_bgr8(s_pic, BW, BH, &s);
    reference(&st, true);
    CHECK_EQ_INT(memcmp(s_pic, s_ref, sizeof s_pic), 0);
    for (i = SETTINGS_STATS_PER_PAGE; i < STATS_COUNT; i++) {
        top = SETTINGS_STATS_Y0 + (i - SETTINGS_STATS_PER_PAGE) * SETTINGS_STATS_H + 2;
        CHECK_EQ_INT(lit(s_pic, SETTINGS_STATS_VALUE_X - 2, top, SETTINGS_STATS_VALUE_X, top + 14,
                         255, 255, 255) > 0, 1);
    }
    top = SETTINGS_STATS_Y0 + (STATS_COUNT - SETTINGS_STATS_PER_PAGE) * SETTINGS_STATS_H + 2;
    CHECK_EQ_INT(lit(s_pic, 0, top, BW, SETTINGS_HINT_Y - 2, 200, 200, 200), 0); /* no row 19 */
    s.more = false;
    settings_draw_bgr8(s_pic, BW, BH, &s);
    CHECK_EQ_INT(SETTINGS_TITLE_Y + FONT_H * 2 <= SETTINGS_STATS_Y0 + 2, 1);
    /* The numbers change what is drawn. */
    st.n[STATS_PLACED] += 1;
    settings_draw_bgr8(s_pic, BW, BH, &s);
    CHECK_EQ_INT(memcmp(s_pic, s_ref, sizeof s_pic) != 0, 1);

    /* No world: NO WORLD OPEN, and no names. */
    s.stats = NULL;
    settings_draw_bgr8(s_pic, BW, BH, &s);
    reference(NULL, false);
    CHECK_EQ_INT(memcmp(s_pic, s_ref, sizeof s_pic), 0);
    CHECK_EQ_INT(lit(s_pic, 0, SETTINGS_STATS_NONE_Y, BW, SETTINGS_STATS_NONE_Y + 14, 255, 255,
                     255) > 0, 1);
    CHECK_EQ_INT(lit(s_pic, 0, 30, BW, 214, 200, 200, 200), 0);

    /* With the page shut it is the list again, STATS its last row. */
    s.stats = &st;
    s.stats_page = false;
    settings_draw_bgr8(s_pic, BW, BH, &s);
    CHECK_EQ_INT(memcmp(s_pic, s_ref, sizeof s_pic) != 0, 1);
    CHECK_EQ_INT(lit(s_pic, SETTINGS_LABEL_X, ROW_TOP(SETTINGS_STATS),
                     SETTINGS_LESS_X, ROW_TOP(SETTINGS_STATS) + SETTINGS_ROW_H,
                     SETTINGS_GOLD_R, SETTINGS_GOLD_G, SETTINGS_GOLD_B) > 0, 1);
}

void test_stats_page(void)
{
    test_row();
    test_open_close();
    test_draw();
}
