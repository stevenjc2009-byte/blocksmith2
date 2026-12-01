#include <string.h>

#include "font.h"
#include "framebuffer.h"
#include "keymap.h"
#include "save.h"
#include "save_internal.h"
#include "settings.h"
#include "test.h"

/* Row 7-13: settings.dat's version 5 bytes (version 4's, row 7-08's
 * camera in 24 and 25, then NEW 3DS SPEED in byte 26, PREVIOUS SLOT and
 * NEXT SLOT's buttons in 27 and 28), kept as they are in version 6 (row
 * 7-12's pack name after them); older files still read, and the NEW 3DS
 * SPEED row's picture on an old 3DS and a New one. */

static void fill(SaveSettings *s)
{
    KeyMap m;

    memset(s, 0, sizeof *s);
    s->view = STREAM_VIEW_MIN;
    s->last = 2;
    s->music = 3;
    s->sound = 4;
    s->look = SAVE_LOOK_MIN;
    s->fps = true;
    s->speed = true;
    keymap_default(&m);
    memcpy(s->keys, m.button, sizeof s->keys);
}

/* Pack in, byte `at` set to v, re-sealed: 1 if it is read (into *out). */
static int with(const SaveSettings *in, int at, int v, SaveSettings *out)
{
    uint8_t buf[SAVE_SETTINGS_SIZE];

    save_settings_pack(in, buf);
    buf[at] = (uint8_t)v;
    seal_as(buf, SAVE_SETTINGS_SIZE, "BS2S", 7u);
    return save_settings_unpack(buf, SAVE_SETTINGS_SIZE, out);
}

static void test_v5(void)
{
    SaveSettings in, out;
    uint8_t buf[SAVE_SETTINGS_SIZE];

    CHECK_EQ_INT(SAVE_SETTINGS_SIZE_V5, 33);
    CHECK_EQ_INT(SAVE_SETTINGS_SIZE, 56);
    fill(&in);
    memset(buf, 0xEE, sizeof buf);
    save_settings_pack(&in, buf);
    CHECK_EQ_INT(memcmp(buf, "BS2S", 4) == 0 && buf[4] == 7 && buf[5] == 0, 1);
    CHECK_EQ_INT(buf[17 + KEYMAP_CAMERA] == KEYMAP_DUP && buf[25] == 0, 1); /* row 7-08's */
    CHECK_EQ_INT(buf[26], 1);
    CHECK_EQ_INT(buf[27] == KEYMAP_ZL && buf[28] == KEYMAP_ZR, 1);
    CHECK_EQ_INT(buf[17 + KEYMAP_SNEAK], KEYMAP_DDOWN);
    in.speed = false;
    save_settings_pack(&in, buf);
    CHECK_EQ_INT(buf[26], 0);
    memset(&out, 0x55, sizeof out);
    CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE, &out), 1);
    CHECK_EQ_INT(out.speed, 0);
    in.speed = true;
    save_settings_pack(&in, buf);
    memset(&out, 0, sizeof out);
    CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE, &out), 1);
    CHECK_EQ_INT(out.speed, 1);
    CHECK_EQ_INT(memcmp(out.keys, in.keys, sizeof in.keys), 0);
    /* The slot keys changed: kept in 27 and 28 and read back. */
    in.keys[KEYMAP_SLOT_PREV] = KEYMAP_DLEFT;
    in.keys[KEYMAP_SLOT_NEXT] = KEYMAP_DRIGHT;
    save_settings_pack(&in, buf);
    CHECK_EQ_INT(buf[27] == KEYMAP_DLEFT && buf[28] == KEYMAP_DRIGHT, 1);
    CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE, &out), 1);
    CHECK_EQ_INT(out.keys[KEYMAP_SLOT_PREV] == KEYMAP_DLEFT &&
                 out.keys[KEYMAP_SLOT_NEXT] == KEYMAP_DRIGHT, 1);
    /* An old action on ZR, the slot key on R: swapped both ways round. */
    fill(&in);
    in.keys[KEYMAP_BREAK] = KEYMAP_ZR;
    in.keys[KEYMAP_SLOT_NEXT] = KEYMAP_R;
    save_settings_pack(&in, buf);
    CHECK_EQ_INT(buf[17 + KEYMAP_BREAK] == KEYMAP_ZR && buf[28] == KEYMAP_R, 1);
    CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE, &out), 1);
    CHECK_EQ_INT(out.keys[KEYMAP_BREAK] == KEYMAP_ZR && out.keys[KEYMAP_SLOT_NEXT] == KEYMAP_R, 1);
    /* Each new byte's range. */
    fill(&in);
    CHECK_EQ_INT(with(&in, 26, 0, &out) && !out.speed, 1);
    CHECK_EQ_INT(with(&in, 26, 1, &out) && out.speed, 1);
    CHECK_EQ_INT(with(&in, 26, 2, &out), 0);
    CHECK_EQ_INT(with(&in, 26, 255, &out), 0);
    CHECK_EQ_INT(with(&in, 27, KEYMAP_BUTTONS, &out), 0);
    CHECK_EQ_INT(with(&in, 28, KEYMAP_BUTTONS, &out), 0);
    CHECK_EQ_INT(with(&in, 27, KEYMAP_R, &out), 0); /* break's */
    CHECK_EQ_INT(with(&in, 28, KEYMAP_ZL, &out), 0); /* previous slot's */
    CHECK_EQ_INT(with(&in, 17 + KEYMAP_PLACE, KEYMAP_ZR, &out), 0); /* next slot's */
    CHECK_EQ_INT(with(&in, 28, KEYMAP_DRIGHT, &out) && out.keys[KEYMAP_SLOT_NEXT] == KEYMAP_DRIGHT,
                 1);
    CHECK_EQ_INT(with(&in, 17 + KEYMAP_PLACE, KEYMAP_DLEFT, &out) &&
                 out.keys[KEYMAP_PLACE] == KEYMAP_DLEFT, 1);
    CHECK_EQ_INT(with(&in, 17 + KEYMAP_PLACE, KEYMAP_DUP, &out), 0); /* the camera's */
    CHECK_EQ_INT(with(&in, 24, KEYMAP_ZL, &out), 0);                 /* previous slot's */
    CHECK_EQ_INT(with(&in, 24, KEYMAP_DLEFT, &out) && out.keys[KEYMAP_CAMERA] == KEYMAP_DLEFT, 1);
    CHECK_EQ_INT(with(&in, 25, SAVE_CAMERA_MODES - 1, &out) && out.camera == SAVE_CAMERA_MODES - 1,
                 1);
    CHECK_EQ_INT(with(&in, 25, SAVE_CAMERA_MODES, &out), 0);
    /* Size and version must agree. */
    save_settings_pack(&in, buf);
    CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE_V3, &out), 0);
    CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE_V4, &out), 0);
    seal_as(buf, SAVE_SETTINGS_SIZE, "BS2S", 3u);
    CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE, &out), 0);
    seal_as(buf, SAVE_SETTINGS_SIZE, "BS2S", 4u);
    CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE, &out), 0);
    seal_as(buf, SAVE_SETTINGS_SIZE, "BS2S", 5u);
    CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE, &out), 0);
    seal_as(buf, SAVE_SETTINGS_SIZE, "BS2S", 8u); /* no version 8 yet */
    CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE, &out), 0);
    seal_as(buf, SAVE_SETTINGS_SIZE_V5, "BS2S", 6u); /* a 33-byte version 6 */
    CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE_V5, &out), 0);
    /* A version 5 file (row 7-13, 33 bytes): the same bytes, no pack name,
     * so the game's own textures. */
    in.keys[KEYMAP_SLOT_NEXT] = KEYMAP_DRIGHT;
    in.speed = false;
    in.camera = 1;
    strcpy(in.pack, "mine");
    save_settings_pack(&in, buf);
    seal_as(buf, SAVE_SETTINGS_SIZE_V5, "BS2S", 5u);
    memset(&out, 0x55, sizeof out);
    CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE_V5, &out), 1);
    CHECK_EQ_INT(out.pack[0], '\0');
    CHECK_EQ_INT(!out.speed && out.camera == 1 && out.last == 2, 1);
    CHECK_EQ_INT(memcmp(out.keys, in.keys, sizeof in.keys), 0);
    buf[26] = 2; /* its own checks still made */
    seal_as(buf, SAVE_SETTINGS_SIZE_V5, "BS2S", 5u);
    CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE_V5, &out), 0);
}

/* A version 4 file (row 7-08, 30 bytes): eight buttons and the camera
 * view in 25 as they were, NEW 3DS SPEED on and the slot keys ZL and ZR,
 * or the first free buttons; a button it never had (ZL, ZR) not read. */
static void test_v4(void)
{
    uint8_t buf[SAVE_SETTINGS_SIZE];
    SaveSettings out;
    static const uint8_t keys[SAVE_KEY_ACTIONS_V4] = { 2, 1, 3, 5, 0, 4, 9, 8 };

    CHECK_EQ_INT(SAVE_SETTINGS_SIZE_V4, 30);
    memset(buf, 0, sizeof buf);
    buf[8] = STREAM_VIEW_MAX;
    buf[9] = 6;
    buf[13] = 7;
    buf[14] = 8;
    buf[15] = SAVE_LOOK_MAX;
    buf[16] = 1;
    memcpy(buf + 17, keys, sizeof keys);
    buf[25] = 2; /* in front */
    seal_as(buf, SAVE_SETTINGS_SIZE_V4, "BS2S", 4u);
    memset(&out, 0x55, sizeof out);
    CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE_V4, &out), 1);
    CHECK_EQ_INT(out.view == STREAM_VIEW_MAX && out.last == 6, 1);
    CHECK_EQ_INT(out.music == 7 && out.sound == 8 && out.look == SAVE_LOOK_MAX, 1);
    CHECK_EQ_INT(out.fps && !out.invert && out.speed, 1);
    CHECK_EQ_INT(out.camera, 2);
    CHECK_EQ_INT(out.pack[0], '\0'); /* row 7-12: the game's own textures */
    CHECK_EQ_INT(memcmp(out.keys, keys, sizeof keys), 0);
    CHECK_EQ_INT(out.keys[KEYMAP_CAMERA], KEYMAP_DLEFT);
    CHECK_EQ_INT(out.keys[KEYMAP_SLOT_PREV] == KEYMAP_ZL && out.keys[KEYMAP_SLOT_NEXT] == KEYMAP_ZR,
                 1);
    /* Its own checks still made. */
    buf[25] = SAVE_CAMERA_MODES;
    seal_as(buf, SAVE_SETTINGS_SIZE_V4, "BS2S", 4u);
    CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE_V4, &out), 0);
    buf[25] = 0;
    buf[24] = 9; /* the camera on D-pad Right too, as sneak */
    seal_as(buf, SAVE_SETTINGS_SIZE_V4, "BS2S", 4u);
    CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE_V4, &out), 0);
    buf[24] = KEYMAP_ZR; /* a version 4 file never had ZR */
    seal_as(buf, SAVE_SETTINGS_SIZE_V4, "BS2S", 4u);
    CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE_V4, &out), 0);
    buf[24] = 8;
    seal_as(buf, SAVE_SETTINGS_SIZE_V4, "BS2S", 5u); /* a 30-byte version 5 */
    CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE_V4, &out), 0);
    seal_as(buf, SAVE_SETTINGS_SIZE_V4, "BS2S", 4u);
    CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE_V4, &out), 1);
}

/* A version 3 file (row 7-03, 28 bytes): its own bytes as they were,
 * NEW 3DS SPEED on and the slot keys ZL and ZR. */
static void test_v3(void)
{
    uint8_t buf[SAVE_SETTINGS_SIZE];
    SaveSettings out;
    static const uint8_t keys[SAVE_KEY_ACTIONS_V3] = { 2, 1, 3, 5, 0, 4, 9 };

    memset(buf, 0, sizeof buf);
    buf[8] = STREAM_VIEW_MAX;
    buf[9] = 6;
    buf[13] = 7;
    buf[14] = 8;
    buf[15] = SAVE_LOOK_MAX;
    buf[16] = 2;
    memcpy(buf + 17, keys, sizeof keys);
    seal_as(buf, SAVE_SETTINGS_SIZE_V3, "BS2S", 3u);
    memset(&out, 0x55, sizeof out);
    CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE_V3, &out), 1);
    CHECK_EQ_INT(out.view == STREAM_VIEW_MAX && out.last == 6, 1);
    CHECK_EQ_INT(out.music == 7 && out.sound == 8 && out.look == SAVE_LOOK_MAX, 1);
    CHECK_EQ_INT(!out.fps && out.invert, 1);
    CHECK_EQ_INT(out.speed, 1);
    CHECK_EQ_INT(memcmp(out.keys, keys, sizeof keys), 0);
    CHECK_EQ_INT(out.keys[KEYMAP_SLOT_PREV] == KEYMAP_ZL && out.keys[KEYMAP_SLOT_NEXT] == KEYMAP_ZR,
                 1);
    CHECK_EQ_INT(out.keys[KEYMAP_CAMERA] == KEYMAP_DUP && out.camera == 0, 1); /* row 7-08 */
    /* Its own checks still made. */
    buf[17] = 9; /* look up on D-pad Right too, as sneak */
    seal_as(buf, SAVE_SETTINGS_SIZE_V3, "BS2S", 3u);
    CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE_V3, &out), 0);
    buf[17] = KEYMAP_ZL; /* a version 3 file never had ZL: two actions on it */
    seal_as(buf, SAVE_SETTINGS_SIZE_V3, "BS2S", 3u);
    CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE_V3, &out), 0);
    buf[17] = 2;
    seal_as(buf, SAVE_SETTINGS_SIZE_V3, "BS2S", 4u); /* a 28-byte version 4 */
    CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE_V3, &out), 0);
}

/* Versions 2 and 1: speed on and every button as out of the box too. */
static void test_v2_v1(void)
{
    uint8_t buf[SAVE_SETTINGS_SIZE];
    SaveSettings out;
    KeyMap m;

    keymap_default(&m);
    memset(buf, 0, sizeof buf);
    buf[8] = STREAM_VIEW_MIN;
    buf[15] = SAVE_LOOK_MIN;
    seal_as(buf, SAVE_SETTINGS_SIZE_V2, "BS2S", 2u);
    memset(&out, 0x55, sizeof out);
    CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE_V2, &out), 1);
    CHECK_EQ_INT(out.speed, 1);
    CHECK_EQ_INT(memcmp(out.keys, m.button, sizeof m.button), 0);
    seal_as(buf, SAVE_SETTINGS_SIZE_V1, "BS2S", 1u);
    memset(&out, 0, sizeof out);
    CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE_V1, &out), 1);
    CHECK_EQ_INT(out.speed, 1);
    CHECK_EQ_INT(memcmp(out.keys, m.button, sizeof m.button), 0);
}

#define BW 320
#define BH 240
static unsigned char s_pic[BW * BH * 3];

static int is_rgb(int x, int y, int r, int g, int b)
{
    const unsigned char *p = &s_pic[(x * BH + (BH - 1 - y)) * 3];

    return p[0] == b && p[1] == g && p[2] == r;
}

/* Pixels of the speed row's band x0..x1-1 that are (r, g, b). */
static int count(int x0, int x1, int r, int g, int b)
{
    int y0 = SETTINGS_ROW_Y0 + SETTINGS_SPEED * SETTINGS_ROW_H, x, y, n = 0;

    for (y = y0; y < y0 + SETTINGS_ROW_H; y++)
        for (x = x0; x < x1; x++)
            n += is_rgb(x, y, r, g, b);
    return n;
}

static void test_draw(void)
{
    Settings s;
    int y0 = SETTINGS_ROW_Y0 + SETTINGS_SPEED * SETTINGS_ROW_H;

    settings_init(&s);
    s.open = true;
    /* A New 3DS: arrow boxes, white ON. */
    s.new3ds = true;
    settings_draw_bgr8(s_pic, BW, BH, &s);
    CHECK_EQ_INT(is_rgb(SETTINGS_LESS_X + 3, y0 + 3, 84, 84, 84), 1);
    CHECK_EQ_INT(is_rgb(SETTINGS_MORE_X + 3, y0 + 3, 84, 84, 84), 1);
    CHECK_EQ_INT(count(0, SETTINGS_LESS_X, 200, 200, 200) > 0, 1); /* its name */
    CHECK_EQ_INT(count(SETTINGS_LESS_X + SETTINGS_ARROW_W, SETTINGS_MORE_X, 255, 255, 255) > 0, 1);
    CHECK_EQ_INT(count(0, BW, 110, 110, 110), 0);
    /* An old 3DS: no boxes, name and N/A in the dim grey, nothing white. */
    s.new3ds = false;
    settings_draw_bgr8(s_pic, BW, BH, &s);
    CHECK_EQ_INT(is_rgb(SETTINGS_LESS_X + 3, y0 + 3, 84, 84, 84), 0);
    CHECK_EQ_INT(is_rgb(SETTINGS_MORE_X + 3, y0 + 3, 84, 84, 84), 0);
    CHECK_EQ_INT(count(0, BW, 255, 255, 255) + count(0, BW, 200, 200, 200), 0);
    CHECK_EQ_INT(count(0, SETTINGS_LESS_X, 110, 110, 110) > 0, 1);
    {
        /* The value is N/A, centred on the value column, between where the
         * arrow boxes go (fxi-: NEW 3DS ONLY ran into the name). */
        static unsigned char ref[BW * BH * 3];
        int x, y, wrong = 0, w2 = font_text_width("N/A", 2);

        fb_fill_bgr8(ref, BW * BH, SETTINGS_BG_R, SETTINGS_BG_G, SETTINGS_BG_B);
        font_draw_bgr8(ref, BW, BH, SETTINGS_VALUE_X - w2 / 2,
                       y0 + (SETTINGS_ROW_H - FONT_H * 2) / 2, "N/A", 2, 110, 110, 110);
        for (y = y0; y < y0 + SETTINGS_ROW_H; y++)
            for (x = SETTINGS_LESS_X; x < BW; x++)
                wrong += memcmp(&s_pic[(x * BH + (BH - 1 - y)) * 3],
                                &ref[(x * BH + (BH - 1 - y)) * 3], 3) != 0;
        CHECK_EQ_INT(wrong, 0);
        CHECK_EQ_INT(SETTINGS_VALUE_X + w2 / 2 <= SETTINGS_MORE_X, 1);
        CHECK_EQ_INT(SETTINGS_VALUE_X - w2 / 2 >= SETTINGS_LESS_X + SETTINGS_ARROW_W, 1);
    }
}

void test_n3ds_save(void)
{
    test_v5();
    test_v4();
    test_v3();
    test_v2_v1();
    test_draw();
}
