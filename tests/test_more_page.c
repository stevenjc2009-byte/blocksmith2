#include <string.h>

#include "fps.h"
#include "font.h"
#include "framebuffer.h"
#include "hotbar.h"
#include "hud.h"
#include "keymap.h"
#include "look.h"
#include "save_internal.h"
#include "save_prefs.h"
#include "settings.h"
#include "test.h"

/* v0.4.0's MORE SETTINGS page (settings_more.c) and what its rows do:
 * FEAT-2 LARGE TEXT, FEAT-11 FIELD OF VIEW, FEAT-3 DEAD ZONE. */

#define BW 320
#define BH 240

static unsigned char s_pic[BW * BH * 3];
static Settings s_set;

static const unsigned char *at(int x, int y)
{
    return &s_pic[(x * BH + (BH - 1 - y)) * 3];
}

/* Pixels of the box x0..x1-1, y0..y1-1 that are (r, g, b). */
static int count_rgb(int x0, int y0, int x1, int y1, int r, int g, int b)
{
    int x, y, n = 0;

    for (y = y0; y < y1; y++)
        for (x = x0; x < x1; x++) {
            const unsigned char *p = at(x, y);

            n += p[0] == b && p[1] == g && p[2] == r;
        }
    return n;
}

static void test_font_hud(void)
{
    CHECK_EQ_INT(font_hud(1), 1); /* out of the box: as before */
    font_set_big(1);
    CHECK_EQ_INT(font_hud(1), 2);
    CHECK_EQ_INT(font_hud(2), 4);
    font_set_big(0);
    CHECK_EQ_INT(font_hud(1), 1);
}

/* A stack's count: twice as tall and wide, still in its slot's corner. */
static void test_count_big(void)
{
    int small, big, x0 = 100, y0 = 100;

    memset(s_pic, 0, sizeof s_pic);
    hotbar_count_draw_bgr8(s_pic, BW, BH, x0, y0, 12);
    small = count_rgb(0, 0, BW, BH, 255, 255, 255);
    font_set_big(1);
    memset(s_pic, 0, sizeof s_pic);
    hotbar_count_draw_bgr8(s_pic, BW, BH, x0, y0, 12);
    font_set_big(0);
    big = count_rgb(0, 0, BW, BH, 255, 255, 255);
    CHECK_EQ_INT(small > 0, 1);
    CHECK_EQ_INT(big, 4 * small);
    CHECK_EQ_INT(count_rgb(x0, y0, x0 + HOTBAR_PITCH, y0 + HOTBAR_PITCH, 255, 255, 255), big);
}

/* The XP level's number: four times the pixels, the bar still drawn. */
static void test_xp_big(void)
{
    static Survival sv;
    int small, big;

    memset(&sv, 0, sizeof sv);
    sv.xp_level = 12;
    memset(s_pic, 0, sizeof s_pic);
    hud_xp_draw_bgr8(s_pic, BW, BH, &sv);
    small = count_rgb(0, 0, BW, BH, 150, 255, 90);
    font_set_big(1);
    memset(s_pic, 0, sizeof s_pic);
    hud_xp_draw_bgr8(s_pic, BW, BH, &sv);
    font_set_big(0);
    big = count_rgb(0, 0, BW, BH, 150, 255, 90);
    CHECK_EQ_INT(small > 0, 1);
    CHECK_EQ_INT(big, 4 * small);
    CHECK_EQ_INT(count_rgb(0, 0, BW, BH, 30, 60, 24) > 0, 1); /* the bar */
}

/* The MORE tab opens the page; its keys and touches; B, R or SELECT shut it. */
static void test_more_page_keys(void)
{
    Settings *s = &s_set;
    int ty = SETTINGS_ROW_Y0 + 2;

    settings_init(s);
    s->open = true;
    CHECK_EQ_INT(s->more_page, 0);
    CHECK_EQ_INT(s->big_text, 0);
    settings_touch(s, SETTINGS_MORE_TAB_X - 1, SETTINGS_MORE_TAB_Y + 2); /* beside it */
    CHECK_EQ_INT(s->more_page, 0);
    settings_touch(s, SETTINGS_MORE_TAB_X + 2, SETTINGS_MORE_TAB_Y + 2);
    CHECK_EQ_INT(s->more_page, 1);
    CHECK_EQ_INT(settings_step(s, 1), 0); /* the list stays as it was */
    CHECK_EQ_INT(settings_key(s, KEYMAP_BIT_DRIGHT), 1);
    CHECK_EQ_INT(s->big_text, 1);
    CHECK_EQ_INT(settings_key(s, KEYMAP_BIT_A), 1);
    CHECK_EQ_INT(s->big_text, 0);
    CHECK_EQ_INT(settings_key(s, KEYMAP_BIT_B), 0);
    CHECK_EQ_INT(s->more_page, 0);
    settings_more_open(s);
    CHECK_EQ_INT(settings_touch(s, SETTINGS_MORE_X + 2, ty), 1);
    CHECK_EQ_INT(s->big_text, 1);
    CHECK_EQ_INT(settings_touch(s, SETTINGS_LABEL_X, ty), 0); /* its name: only chosen */
    CHECK_EQ_INT(s->big_text, 1);
    CHECK_EQ_INT(s->more_page, 1);
    settings_touch(s, SETTINGS_LESS_X + 2, SETTINGS_HINT_Y); /* off the rows */
    CHECK_EQ_INT(s->more_page, 0);
    settings_more_open(s);
    settings_key(s, KEYMAP_BIT_R);
    CHECK_EQ_INT(s->more_page, 0);
    settings_more_open(s);
    settings_toggle(s);
    CHECK_EQ_INT(s->more_page, 0);
    CHECK_EQ_INT(SETTINGS_MORE_TAB_X + SETTINGS_MORE_TAB_W <=
                     BW / 2 - font_text_width("SETTINGS", 2) / 2, 1); /* clear of the title */
    CHECK_EQ_INT(SETTINGS_MORE_TAB_X >= FPS_BOX_X + font_text_width("30 FPS", FPS_SCALE) + 2 * FPS_PAD, 1); /* and of SHOW FPS's box */
    CHECK_EQ_INT(SETTINGS_MORE_TAB_Y + SETTINGS_MORE_TAB_H <= SETTINGS_ROW_Y0, 1);
}

/* Kept in prefs.dat byte 9; anything but 1 reads as OFF. */
static void test_more_kept(void)
{
    SaveSettings kept, back;
    uint8_t buf[SAVE_PREFS_SIZE];

    settings_init(&s_set);
    s_set.big_text = true;
    memset(&kept, 0, sizeof kept);
    settings_keep(&s_set, &kept);
    CHECK_EQ_INT(kept.big_text, 1);
    save_prefs_pack(&kept, buf);
    CHECK_EQ_INT(buf[9], 1);
    memset(&back, 0, sizeof back);
    CHECK_EQ_INT(save_prefs_unpack(buf, sizeof buf, &back), 1);
    CHECK_EQ_INT(back.big_text, 1);
    settings_init(&s_set);
    settings_take(&s_set, &back);
    CHECK_EQ_INT(s_set.big_text, 1);
    buf[9] = 7;
    seal_as(buf, SAVE_PREFS_SIZE, "BS2P", SAVE_PREFS_VERSION);
    CHECK_EQ_INT(save_prefs_unpack(buf, sizeof buf, &back), 1);
    CHECK_EQ_INT(back.big_text, 0);
    save_prefs_default(&back);
    CHECK_EQ_INT(back.big_text, 0);
}

/* The list's MORE tab, and the page: its title, the chosen row in gold. */
static void test_more_draw(void)
{
    int tab, gold;

    settings_init(&s_set);
    settings_draw_bgr8(s_pic, BW, BH, &s_set);
    tab = count_rgb(SETTINGS_MORE_TAB_X, SETTINGS_MORE_TAB_Y, SETTINGS_MORE_TAB_X + SETTINGS_MORE_TAB_W,
                    SETTINGS_MORE_TAB_Y + SETTINGS_MORE_TAB_H, 255, 255, 255);
    CHECK_EQ_INT(tab > 0, 1); /* "R MORE" */
    settings_more_open(&s_set);
    settings_draw_bgr8(s_pic, BW, BH, &s_set);
    gold = count_rgb(0, SETTINGS_ROW_Y0, BW, SETTINGS_ROW_Y0 + SETTINGS_ROW_H, SETTINGS_GOLD_R,
                     SETTINGS_GOLD_G, SETTINGS_GOLD_B);
    CHECK_EQ_INT(gold > 0, 1);
    CHECK_EQ_INT(count_rgb(0, SETTINGS_TITLE_Y, BW, SETTINGS_TITLE_Y + 14, 255, 255, 255) > 0, 1);
    CHECK_EQ_INT(count_rgb(0, SETTINGS_ROW_Y0 + SETTINGS_ROW_H, BW, SETTINGS_HINT_Y, SETTINGS_GOLD_R,
                           SETTINGS_GOLD_G, SETTINGS_GOLD_B), 0); /* one row chosen */
}

/* FEAT-11 FIELD OF VIEW: 60 out of the box, 5 a step, up to 90 on a New
 * 3DS and 70 on an Old one (a wider kept choice is used as 70 there). */
static void test_fov(void)
{
    Settings *s = &s_set;
    char text[8];

    settings_init(s);
    CHECK_EQ_INT(s->fov, 60);
    CHECK_EQ_INT(settings_fov_used(s), 60);
    CHECK_NEAR(settings_fov_rad(s), 1.04720f, 0.0001f); /* pi/3, as before */
    s->new3ds = true;
    settings_more_open(s);
    settings_key(s, KEYMAP_BIT_DDOWN);
    CHECK_EQ_INT(s->more_row, SETTINGS_MORE_FOV);
    CHECK_EQ_INT(settings_key(s, KEYMAP_BIT_DLEFT), 0); /* 60 is the least */
    CHECK_EQ_INT(s->fov, 60);
    CHECK_EQ_INT(settings_key(s, KEYMAP_BIT_DRIGHT), 1);
    CHECK_EQ_INT(s->fov, 65);
    settings_more_value_text(s, SETTINGS_MORE_FOV, text);
    CHECK_EQ_INT(strcmp(text, "65"), 0);
    for (int i = 0; i < 10; i++)
        settings_key(s, KEYMAP_BIT_A);
    CHECK_EQ_INT(s->fov, 90); /* stops at 90 */
    CHECK_EQ_INT(settings_key(s, KEYMAP_BIT_DRIGHT), 0);
    CHECK_NEAR(settings_fov_rad(s), 1.57080f, 0.0001f);
    s->new3ds = false; /* kept from a New 3DS, loaded on an Old one */
    CHECK_EQ_INT(settings_fov_used(s), 70);
    settings_more_value_text(s, SETTINGS_MORE_FOV, text);
    CHECK_EQ_INT(strcmp(text, "70"), 0);
    CHECK_EQ_INT(settings_key(s, KEYMAP_BIT_DLEFT), 1);
    CHECK_EQ_INT(s->fov, 65); /* a step down from what is used */
    settings_key(s, KEYMAP_BIT_DRIGHT);
    CHECK_EQ_INT(settings_key(s, KEYMAP_BIT_DRIGHT), 0); /* 70 is the most here */
    CHECK_EQ_INT(s->fov, 70);
}

/* FEAT-11 kept in prefs.dat byte 10; out of range (0 too) reads as 60. */
static void test_fov_kept(void)
{
    SaveSettings kept, back;
    uint8_t buf[SAVE_PREFS_SIZE];

    settings_init(&s_set);
    s_set.fov = 85;
    memset(&kept, 0, sizeof kept);
    settings_keep(&s_set, &kept);
    CHECK_EQ_INT(kept.fov, 85);
    save_prefs_pack(&kept, buf);
    CHECK_EQ_INT(buf[10], 85);
    memset(&back, 0, sizeof back);
    CHECK_EQ_INT(save_prefs_unpack(buf, sizeof buf, &back), 1);
    CHECK_EQ_INT(back.fov, 85);
    settings_init(&s_set);
    settings_take(&s_set, &back);
    CHECK_EQ_INT(s_set.fov, 85);
    buf[10] = 0;
    seal_as(buf, SAVE_PREFS_SIZE, "BS2P", SAVE_PREFS_VERSION);
    CHECK_EQ_INT(save_prefs_unpack(buf, sizeof buf, &back), 1);
    CHECK_EQ_INT(back.fov, 60);
    buf[10] = 95;
    seal_as(buf, SAVE_PREFS_SIZE, "BS2P", SAVE_PREFS_VERSION);
    CHECK_EQ_INT(save_prefs_unpack(buf, sizeof buf, &back), 1);
    CHECK_EQ_INT(back.fov, 60);
    back.fov = 200; /* a bad kept value leaves the setting as it was */
    settings_take(&s_set, &back);
    CHECK_EQ_INT(s_set.fov, 85);
    save_prefs_default(&back);
    CHECK_EQ_INT(back.fov, 60);
}

/* FEAT-3 DEAD ZONE: 15 out of the box (as LOOK_STICK_DEAD), 5 .. 45 in
 * steps of 5 on a New 3DS, "--" and unmoved on an Old one; kept in
 * prefs.dat byte 11; and look_rates() ignores pushes up to it. */
static void test_dead(void)
{
    Settings *s = &s_set;
    SaveSettings kept, back;
    uint8_t buf[SAVE_PREFS_SIZE];
    LookInput in = { 0 };
    float yaw, pitch, small;
    char text[8];
    int i;

    settings_init(s);
    CHECK_EQ_INT(s->dead, LOOK_STICK_DEAD);
    settings_more_open(s);
    settings_key(s, KEYMAP_BIT_DDOWN);
    settings_key(s, KEYMAP_BIT_DDOWN);
    CHECK_EQ_INT(s->more_row, SETTINGS_MORE_DEAD);
    CHECK_EQ_INT(settings_key(s, KEYMAP_BIT_DRIGHT), 0); /* an Old 3DS: no C-stick */
    CHECK_EQ_INT(s->dead, 15);
    settings_more_value_text(s, SETTINGS_MORE_DEAD, text);
    CHECK_EQ_INT(strcmp(text, "--"), 0);
    s->new3ds = true;
    CHECK_EQ_INT(settings_key(s, KEYMAP_BIT_DRIGHT), 1);
    CHECK_EQ_INT(s->dead, 20);
    settings_more_value_text(s, SETTINGS_MORE_DEAD, text);
    CHECK_EQ_INT(strcmp(text, "20"), 0);
    for (i = 0; i < 10; i++)
        settings_key(s, KEYMAP_BIT_DLEFT);
    CHECK_EQ_INT(s->dead, 5);
    for (i = 0; i < 10; i++)
        settings_key(s, KEYMAP_BIT_A);
    CHECK_EQ_INT(s->dead, 45);
    in.cx = 30; /* a push of 30: turns at the default, not inside 45 */
    look_rates(&in, 120.0f, false, &yaw, &pitch);
    small = yaw;
    CHECK_EQ_INT(small > 0.0f, 1);
    in.dead = s->dead;
    look_rates(&in, 120.0f, false, &yaw, &pitch);
    CHECK_EQ_INT(yaw == 0.0f, 1);
    in.cx = LOOK_STICK_FULL; /* full push: full speed whatever the zone */
    look_rates(&in, 120.0f, false, &yaw, &pitch);
    CHECK_NEAR(yaw, 120.0f * 3.14159265f / 180.0f, 0.001f);
    in.cx = 30;
    in.dead = 25;
    look_rates(&in, 120.0f, false, &yaw, &pitch);
    CHECK_EQ_INT(yaw > 0.0f && yaw < small, 1);
    memset(&kept, 0, sizeof kept);
    settings_keep(s, &kept);
    save_prefs_pack(&kept, buf);
    CHECK_EQ_INT(buf[11], 45);
    CHECK_EQ_INT(save_prefs_unpack(buf, sizeof buf, &back), 1);
    settings_init(s);
    settings_take(s, &back);
    CHECK_EQ_INT(s->dead, 45);
    buf[11] = 50;
    seal_as(buf, SAVE_PREFS_SIZE, "BS2P", SAVE_PREFS_VERSION);
    CHECK_EQ_INT(save_prefs_unpack(buf, sizeof buf, &back), 1);
    CHECK_EQ_INT(back.dead, 15);
    save_prefs_default(&back);
    CHECK_EQ_INT(back.dead, 15);
}

void test_more_page(void)
{
    test_font_hud();
    test_count_big();
    test_xp_big();
    test_more_page_keys();
    test_more_kept();
    test_more_draw();
    test_fov();
    test_fov_kept();
    test_dead(); /* FEAT-3 */
}
