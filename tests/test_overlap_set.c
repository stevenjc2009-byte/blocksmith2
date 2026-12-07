#include <string.h>

#include "save.h"
#include "save_internal.h"
#include "settings.h"
#include "test.h"

/* OPT-3: the OVERLAP row (the CPU making the next frame while the GPU
 * draws this one; gpu.h): off out of the box, after NEW 3DS SPEED, flipped
 * like the other ON/OFF rows, kept in settings.dat as bit 4 of the flags
 * byte (16), which a version 7 file without it reads as off. */

#define ROW_TOP(r) (SETTINGS_ROW_Y0 + (r) * SETTINGS_ROW_H)

static void test_row(void)
{
    Settings s;
    char text[SETTINGS_TEXT];

    settings_init(&s);
    CHECK_EQ_INT(s.overlap, 0); /* off: the game as before OPT-3 */
    CHECK_EQ_INT(SETTINGS_OVERLAP, SETTINGS_SPEED + 1);
    CHECK_EQ_INT(SETTINGS_CONTROLS, SETTINGS_OVERLAP + 1);
    settings_value_text(&s, SETTINGS_OVERLAP, text);
    CHECK_EQ_INT(strcmp(text, "OFF"), 0);
    s.row = SETTINGS_OVERLAP;
    CHECK_EQ_INT(settings_step(&s, 1), 1);
    CHECK_EQ_INT(s.overlap, 1);
    settings_value_text(&s, SETTINGS_OVERLAP, text);
    CHECK_EQ_INT(strcmp(text, "ON"), 0);
    CHECK_EQ_INT(settings_step(&s, -1), 1);
    CHECK_EQ_INT(s.overlap, 0);
    CHECK_EQ_INT(settings_press(&s), 1); /* A flips it */
    CHECK_EQ_INT(s.overlap, 1);
    s.new3ds = false; /* an old 3DS has it too: it is not the New 3DS's speed */
    CHECK_EQ_INT(settings_press(&s), 1);
    CHECK_EQ_INT(s.overlap, 0);
    /* A tap on its right box flips it. */
    s.row = SETTINGS_VIEW;
    CHECK_EQ_INT(settings_touch(&s, SETTINGS_MORE_X + 4, ROW_TOP(SETTINGS_OVERLAP) + 1), 1);
    CHECK_EQ_INT(s.row, SETTINGS_OVERLAP);
    CHECK_EQ_INT(s.overlap, 1);
    /* Twelve rows still end above the hint. */
    CHECK_EQ_INT(SETTINGS_ROWS, 12);
    CHECK_EQ_INT(ROW_TOP(SETTINGS_ROWS) + 4 <= SETTINGS_HINT_Y, 1);
    CHECK_EQ_INT(SETTINGS_ROW_H >= 14 + 1, 1); /* the words, twice the font's 7 rows, fit */
}

static void test_kept(void)
{
    Settings s, back;
    SaveSettings k, out;
    uint8_t buf[SAVE_SETTINGS_SIZE];

    settings_init(&s);
    memset(&k, 0, sizeof k);
    s.overlap = true;
    settings_keep(&s, &k);
    CHECK_EQ_INT(k.overlap, 1);
    k.last = 1;
    save_settings_pack(&k, buf);
    CHECK_EQ_INT(buf[16] & 4, 4);
    memset(&out, 0x55, sizeof out);
    CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE, &out), 1);
    CHECK_EQ_INT(out.overlap, 1);
    CHECK_EQ_INT(out.fps == k.fps && out.invert == k.invert, 1); /* its neighbours as they were */
    settings_init(&back);
    settings_take(&back, &out);
    CHECK_EQ_INT(back.overlap, 1);
    k.overlap = false;
    save_settings_pack(&k, buf);
    CHECK_EQ_INT(buf[16] & 4, 0);
    CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE, &out), 1);
    CHECK_EQ_INT(out.overlap, 0);
    settings_take(&back, &out);
    CHECK_EQ_INT(back.overlap, 0);
    /* A flag past 7 is not a settings.dat. */
    k.overlap = true;
    save_settings_pack(&k, buf);
    buf[16] |= 8;
    seal_as(buf, SAVE_SETTINGS_SIZE, "BS2S", 7u);
    CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE, &out), 0);
    /* An older file (version 6, row 7-12) never had it: bit 4 there is still
     * out of range, and without it OVERLAP is off. */
    save_settings_pack(&k, buf);
    seal_as(buf, SAVE_SETTINGS_SIZE_V6, "BS2S", 6u);
    CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE_V6, &out), 0);
    buf[16] &= 3;
    seal_as(buf, SAVE_SETTINGS_SIZE_V6, "BS2S", 6u);
    out.overlap = true;
    CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE_V6, &out), 1);
    CHECK_EQ_INT(out.overlap, 0);
}

void test_overlap_set(void)
{
    test_row();
    test_kept();
}
