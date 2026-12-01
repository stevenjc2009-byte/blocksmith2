#include <math.h>
#include <string.h>

#include "font.h"
#include "framebuffer.h"
#include "photo.h"
#include "settings.h"
#include "test.h"
#include "walk.h"

/* Row 7-11: photo mode (photo.h): asking for it on the settings screen,
 * starting and ending it (SELECT, EXIT, dying), the frozen time, the
 * flying camera (which way, how far), the bottom screen's boxes and
 * message, and its pictures. */

#define BW 320
#define BH 240

static unsigned char s_pic[BW * BH * 3];

static const unsigned char *at(int x, int y)
{
    return &s_pic[(x * BH + (BH - 1 - y)) * 3];
}

static int is_rgb(const unsigned char *p, int r, int g, int b)
{
    return p[0] == b && p[1] == g && p[2] == r;
}

/* Pixels of the box x0..x1-1, y0..y1-1 that are (r, g, b). */
static int count_rgb(int x0, int y0, int x1, int y1, int r, int g, int b)
{
    int x, y, n = 0;

    for (y = y0; y < y1; y++)
        for (x = x0; x < x1; x++)
            n += is_rgb(at(x, y), r, g, b);
    return n;
}

static int btn_mid_x(int b)
{
    return PHOTO_BTN_X0 + b * (PHOTO_BTN_W + PHOTO_BTN_GAP) + PHOTO_BTN_W / 2;
}

static void test_ask_and_start(void)
{
    Settings s;
    Camera eye = { 3.0f, 70.0f, -5.0f, 1.0f, 0.2f };

    settings_init(&s);
    CHECK_EQ_INT(s.photo.on || s.photo.ask || s.photo.frozen, 0);
    /* Y on the list asks; on a page it does nothing. */
    s.open = true;
    s.controls = true;
    settings_photo(&s);
    CHECK_EQ_INT(s.photo.ask, 0);
    s.controls = false;
    settings_photo(&s);
    CHECK_EQ_INT(s.photo.ask, 1);
    CHECK_EQ_INT(s.open, 1); /* shut on the next frame, so this tap is not the game's */
    /* A dead player never starts it; the ask goes. */
    CHECK_EQ_INT(settings_photo_step(&s, &eye, true), 0);
    CHECK_EQ_INT(s.photo.on || s.photo.ask, 0);
    CHECK_EQ_INT(s.open, 1);
    /* Alive: the screen shuts, it starts where at is, time going. */
    settings_photo(&s);
    s.photo.frozen = true;
    CHECK_EQ_INT(settings_photo_step(&s, &eye, false), 1);
    CHECK_EQ_INT(s.photo.on && !s.photo.ask && !s.open && !s.photo.frozen, 1);
    CHECK_NEAR(s.photo.cam.x, 3.0f, 1e-6);
    CHECK_NEAR(s.photo.cam.y, 70.0f, 1e-6);
    CHECK_NEAR(s.photo.cam.z, -5.0f, 1e-6);
    CHECK_NEAR(s.photo.cam.yaw, 1.0f, 1e-6);
    CHECK_NEAR(s.photo.cam.pitch, 0.2f, 1e-6);
    CHECK_EQ_INT(settings_photo_step(&s, &eye, false), 1); /* and stays */
    /* SELECT ends it and does not open the settings. */
    settings_select(&s);
    CHECK_EQ_INT(s.photo.on || s.open, 0);
    CHECK_EQ_INT(settings_photo_step(&s, &eye, false), 0);
    settings_select(&s); /* off: SELECT is the settings' again */
    CHECK_EQ_INT(s.open, 1);
    /* EXIT ends it on the next frame; dying ends it too. */
    settings_photo(&s);
    settings_photo_step(&s, &eye, false);
    photo_press(&s.photo, photo_button_at(btn_mid_x(PHOTO_BTN_EXIT), PHOTO_BTN_Y + 5));
    CHECK_EQ_INT(s.photo.on && s.photo.quit, 1);
    CHECK_EQ_INT(settings_photo_step(&s, &eye, false), 0);
    CHECK_EQ_INT(s.photo.on || s.photo.quit, 0);
    s.open = true;
    settings_photo(&s);
    settings_photo_step(&s, &eye, false);
    CHECK_EQ_INT(settings_photo_step(&s, &eye, true), 0);
    CHECK_EQ_INT(s.photo.on, 0);
    /* The PHOTO box asks, from the list only; a touch beside it does not. */
    s.open = true;
    CHECK_EQ_INT(settings_touch(&s, PHOTO_TAB_X + 2, PHOTO_TAB_Y + 2), 0);
    CHECK_EQ_INT(s.photo.ask, 1);
    s.photo.ask = false;
    CHECK_EQ_INT(settings_touch(&s, PHOTO_TAB_X + PHOTO_TAB_W, PHOTO_TAB_Y + 2), 0);
    CHECK_EQ_INT(settings_touch(&s, PHOTO_TAB_X - 1, PHOTO_TAB_Y + 2), 0);
    CHECK_EQ_INT(settings_touch(&s, 288, 5), 0); /* test_settings.c's "outside the rows" */
    CHECK_EQ_INT(s.photo.ask, 0);
    CHECK_EQ_INT(photo_tab_hit(PHOTO_TAB_X + PHOTO_TAB_W - 1, PHOTO_TAB_Y + PHOTO_TAB_H - 1), 1);
    CHECK_EQ_INT(photo_tab_hit(PHOTO_TAB_X, PHOTO_TAB_Y + PHOTO_TAB_H), 0);
    CHECK_EQ_INT(PHOTO_TAB_Y + PHOTO_TAB_H <= SETTINGS_ROW_Y0, 1);
    s.stats_page = true;
    settings_touch(&s, PHOTO_TAB_X + 2, PHOTO_TAB_Y + 2);
    CHECK_EQ_INT(s.photo.ask, 0);
}

static void test_time(void)
{
    Photo p;
    Camera eye = { 0 };

    photo_init(&p);
    CHECK_NEAR(photo_time(&p, 0.05f), 0.05f, 1e-7);
    p.frozen = true; /* frozen but not up: time goes */
    CHECK_NEAR(photo_time(&p, 0.05f), 0.05f, 1e-7);
    photo_enter(&p, &eye);
    CHECK_NEAR(photo_time(&p, 0.05f), 0.05f, 1e-7);
    photo_press(&p, PHOTO_BTN_FREEZE);
    CHECK_EQ_INT(p.frozen, 1);
    CHECK_NEAR(photo_time(&p, 0.05f), 0.0f, 1e-9);
    photo_press(&p, PHOTO_BTN_FREEZE);
    CHECK_NEAR(photo_time(&p, 0.05f), 0.05f, 1e-7);
    photo_press(&p, PHOTO_BTN_FREEZE);
    photo_leave(&p);
    CHECK_NEAR(photo_time(&p, 0.05f), 0.05f, 1e-7);
    photo_press(&p, PHOTO_BTN_SHOOT);
    CHECK_EQ_INT(p.shoot, 1);
    photo_press(&p, -1); /* nothing */
    CHECK_EQ_INT(p.shoot && !p.quit, 1);
}

static void test_fly(void)
{
    Photo p;
    Camera eye = { 10.0f, 60.0f, 20.0f, 0.0f, 0.0f };
    int i;

    photo_init(&p);
    photo_enter(&p, &eye);
    /* Facing north (yaw 0), a full push forward goes north (-z) at
     * PHOTO_SPEED; the player's eye does not move. */
    photo_fly(&p, 0.0f, 0.0f, 0, WALK_PAD_FULL, 0, 0.5f, &eye);
    CHECK_NEAR(p.cam.z, 20.0f - PHOTO_SPEED * 0.5f, 1e-4);
    CHECK_NEAR(p.cam.x, 10.0f, 1e-4);
    CHECK_NEAR(p.cam.y, 60.0f, 1e-4);
    CHECK_NEAR(eye.z, 20.0f, 0);
    /* Pushed right goes east (+x); rise goes up, -1 down. */
    photo_fly(&p, 0.0f, 0.0f, WALK_PAD_FULL, 0, 0, 0.5f, &eye);
    CHECK_NEAR(p.cam.x, 10.0f + PHOTO_SPEED * 0.5f, 1e-4);
    photo_fly(&p, 0.0f, 0.0f, 0, 0, 1, 0.25f, &eye);
    CHECK_NEAR(p.cam.y, 60.0f + PHOTO_SPEED * 0.25f, 1e-4);
    photo_fly(&p, 0.0f, 0.0f, 0, 0, -1, 0.5f, &eye);
    CHECK_NEAR(p.cam.y, 60.0f - PHOTO_SPEED * 0.25f, 1e-4);
    /* Turning: by rate times dt, then the push goes the new way (east). */
    photo_fly(&p, 1.5707963f, 0.4f, 0, WALK_PAD_FULL, 0, 1.0f, &eye);
    CHECK_NEAR(p.cam.yaw, 1.5707963f, 1e-4);
    CHECK_NEAR(p.cam.pitch, 0.4f, 1e-4);
    CHECK_NEAR(p.cam.x, 10.0f + PHOTO_SPEED * 1.5f, 1e-3);
    /* Never further than PHOTO_REACH from the eye on any axis. */
    for (i = 0; i < 40; i++)
        photo_fly(&p, 0.0f, 0.0f, 0, WALK_PAD_FULL, 1, 1.0f, &eye);
    CHECK_NEAR(p.cam.x, 10.0f + PHOTO_REACH, 1e-4);
    CHECK_NEAR(p.cam.y, 60.0f + PHOTO_REACH, 1e-4);
    for (i = 0; i < 40; i++)
        photo_fly(&p, 0.0f, 0.0f, -WALK_PAD_FULL, -WALK_PAD_FULL, -1, 1.0f, &eye);
    CHECK_NEAR(p.cam.x, 10.0f - PHOTO_REACH, 1e-4);
    CHECK_NEAR(p.cam.y, 60.0f - PHOTO_REACH, 1e-4);
    CHECK_NEAR(p.cam.z, 20.0f - PHOTO_REACH, 1e-4); /* facing east: pad left is north */
    /* The eye moving (the player falling) pulls the camera along. */
    eye.z = 100.0f;
    photo_fly(&p, 0.0f, 0.0f, 0, 0, 0, 0.1f, &eye);
    CHECK_NEAR(p.cam.z, 100.0f - PHOTO_REACH, 1e-4);
}

static void test_boxes_and_message(void)
{
    Photo p;
    char text[PHOTO_TEXT];
    int b;

    for (b = 0; b < PHOTO_BTNS; b++) {
        int x0 = PHOTO_BTN_X0 + b * (PHOTO_BTN_W + PHOTO_BTN_GAP);

        CHECK_EQ_INT(photo_button_at(x0, PHOTO_BTN_Y), b);
        CHECK_EQ_INT(photo_button_at(x0 + PHOTO_BTN_W - 1, PHOTO_BTN_Y + PHOTO_BTN_H - 1), b);
        CHECK_EQ_INT(photo_button_at(x0 - 1, PHOTO_BTN_Y + 5), -1);
        CHECK_EQ_INT(photo_button_at(x0 + 5, PHOTO_BTN_Y - 1), -1);
        CHECK_EQ_INT(photo_button_at(x0 + 5, PHOTO_BTN_Y + PHOTO_BTN_H), -1);
    }
    CHECK_EQ_INT(PHOTO_BTN_X0 + 3 * PHOTO_BTN_W + 2 * PHOTO_BTN_GAP <= BW, 1);
    photo_init(&p);
    photo_msg_text(&p, text);
    CHECK_EQ_INT(strcmp(text, ""), 0);
    photo_said(&p, PHOTO_MSG_SAVED, 7);
    photo_msg_text(&p, text);
    CHECK_EQ_INT(strcmp(text, "SAVED 0007"), 0);
    photo_said(&p, PHOTO_MSG_SAVED, 1234);
    photo_msg_text(&p, text);
    CHECK_EQ_INT(strcmp(text, "SAVED 1234"), 0);
    photo_said(&p, PHOTO_MSG_FULL, 0);
    photo_msg_text(&p, text);
    CHECK_EQ_INT(strcmp(text, "PHOTOS FULL"), 0);
    photo_said(&p, PHOTO_MSG_FAILED, 0);
    photo_msg_text(&p, text);
    CHECK_EQ_INT(strcmp(text, "PHOTO FAILED"), 0);
    photo_tick(&p, PHOTO_MSG_SECS - 0.1f);
    CHECK_EQ_INT(p.msg, PHOTO_MSG_FAILED);
    photo_tick(&p, 0.2f);
    CHECK_EQ_INT(p.msg, PHOTO_MSG_NONE);
    photo_msg_text(&p, text);
    CHECK_EQ_INT(strcmp(text, ""), 0);
}

/* Text drawn white at (x, y), scale 2, found in the picture? */
static int text_there(int x, int y, const char *text, int r, int g, int b)
{
    static unsigned char ref[BW * BH * 3];
    int i, xx, yy, lit = 0, wrong = 0, wd = font_text_width(text, 2);

    memset(ref, 0, sizeof ref);
    font_draw_bgr8(ref, BW, BH, x, y, text, 2, 255, 255, 255);
    for (xx = x; xx < x + wd && xx < BW; xx++)
        for (yy = y; yy < y + FONT_H * 2; yy++) {
            i = (xx * BH + (BH - 1 - yy)) * 3;
            if (ref[i] == 255) {
                lit++;
                wrong += !is_rgb(at(xx, yy), r, g, b);
            }
        }
    return lit > 0 && wrong == 0;
}

static void test_draw(void)
{
    Photo p;
    KeyMap keys;
    Settings s;
    int frozen_x = PHOTO_BTN_X0 + PHOTO_BTN_W + PHOTO_BTN_GAP;

    keymap_default(&keys);
    photo_init(&p);
    photo_draw_bgr8(s_pic, BW, BH, &p, &keys);
    CHECK_EQ_INT(text_there(BW / 2 - font_text_width("PHOTO MODE", 2) / 2, PHOTO_TITLE_Y,
                            "PHOTO MODE", 255, 255, 255), 1);
    /* Each line's button as the controls page has it: R takes, L freezes. */
    CHECK_EQ_INT(text_there(PHOTO_KEY_X, PHOTO_HINT_Y0 + 4 * PHOTO_HINT_H, "R", 255, 255, 255), 1);
    CHECK_EQ_INT(text_there(PHOTO_KEY_X, PHOTO_HINT_Y0 + 5 * PHOTO_HINT_H, "L", 255, 255, 255), 1);
    CHECK_EQ_INT(text_there(PHOTO_KEY_X, PHOTO_HINT_Y0 + 2 * PHOTO_HINT_H, "D-PAD UP", 255, 255,
                            255), 1);
    keymap_assign(&keys, KEYMAP_BREAK, KEYMAP_DRIGHT); /* break moved: the line follows */
    photo_draw_bgr8(s_pic, BW, BH, &p, &keys);
    CHECK_EQ_INT(text_there(PHOTO_KEY_X, PHOTO_HINT_Y0 + 4 * PHOTO_HINT_H, "D-PAD RIGHT", 255,
                            255, 255), 1);
    /* Three grey boxes; FREEZE gold while the time is frozen. */
    CHECK_EQ_INT(count_rgb(frozen_x, PHOTO_BTN_Y, frozen_x + PHOTO_BTN_W, PHOTO_BTN_Y + 4, 84, 84,
                           84), PHOTO_BTN_W * 4);
    CHECK_EQ_INT(count_rgb(PHOTO_BTN_X0, PHOTO_BTN_Y, PHOTO_BTN_X0 + 3, PHOTO_BTN_Y + 3, 84, 84,
                           84), 9);
    p.frozen = true;
    photo_draw_bgr8(s_pic, BW, BH, &p, &keys);
    CHECK_EQ_INT(count_rgb(frozen_x, PHOTO_BTN_Y, frozen_x + PHOTO_BTN_W, PHOTO_BTN_Y + 4,
                           SETTINGS_GOLD_R, SETTINGS_GOLD_G, SETTINGS_GOLD_B), PHOTO_BTN_W * 4);
    /* The message, gold, only while it lasts. */
    CHECK_EQ_INT(count_rgb(0, PHOTO_MSG_Y, BW, PHOTO_MSG_Y + 14, SETTINGS_GOLD_R, SETTINGS_GOLD_G,
                           SETTINGS_GOLD_B), 0);
    photo_said(&p, PHOTO_MSG_SAVED, 3);
    photo_draw_bgr8(s_pic, BW, BH, &p, &keys);
    CHECK_EQ_INT(text_there(BW / 2 - font_text_width("SAVED 0003", 2) / 2, PHOTO_MSG_Y,
                            "SAVED 0003", SETTINGS_GOLD_R, SETTINGS_GOLD_G, SETTINGS_GOLD_B), 1);
    /* The settings list has its PHOTO box; the title stays whole. */
    settings_init(&s);
    s.open = true;
    settings_draw_bgr8(s_pic, BW, BH, &s);
    CHECK_EQ_INT(count_rgb(PHOTO_TAB_X, PHOTO_TAB_Y, PHOTO_TAB_X + PHOTO_TAB_W,
                           PHOTO_TAB_Y + 2, 84, 84, 84), PHOTO_TAB_W * 2);
    CHECK_EQ_INT(count_rgb(PHOTO_TAB_X, PHOTO_TAB_Y, PHOTO_TAB_X + PHOTO_TAB_W,
                           PHOTO_TAB_Y + PHOTO_TAB_H, 255, 255, 255) > 0, 1);
    CHECK_EQ_INT(BW / 2 + font_text_width("SETTINGS", 2) / 2 < PHOTO_TAB_X, 1);
    s.controls = true; /* not on a page */
    settings_draw_bgr8(s_pic, BW, BH, &s);
    CHECK_EQ_INT(count_rgb(PHOTO_TAB_X, PHOTO_TAB_Y, PHOTO_TAB_X + PHOTO_TAB_W,
                           PHOTO_TAB_Y + 2, 84, 84, 84), 0);
}

void test_photo(void)
{
    test_ask_and_start();
    test_time();
    test_fly();
    test_boxes_and_message();
    test_draw();
}
