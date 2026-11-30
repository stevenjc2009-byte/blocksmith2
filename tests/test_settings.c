#include <string.h>

#include "settings.h"
#include "test.h"

/* Rows 2-02 and 7-02: the settings screen's rows, keys and touches;
 * test_settings_draw.c checks its picture. */

#define ROW_TOP(r) (SETTINGS_ROW_Y0 + (r) * SETTINGS_ROW_H)

static void test_init(void)
{
    Settings s;

    memset(&s, 0x5A, sizeof s);
    settings_init(&s);
    CHECK_EQ_INT(s.open || s.controls, 0);
    CHECK_EQ_INT(s.row, SETTINGS_VIEW);
    CHECK_EQ_INT(s.view, STREAM_VIEW_DEFAULT);
    CHECK_EQ_INT(s.music, SETTINGS_VOLUME_MAX);
    CHECK_EQ_INT(s.sound, SETTINGS_VOLUME_MAX);
    CHECK_EQ_INT(s.fps, 1);
    CHECK_EQ_INT(s.look, SETTINGS_LOOK_DEFAULT);
    CHECK_EQ_INT(s.invert, 0);
    /* The default look speed turns as fast as the game did before row 7-02. */
    CHECK_NEAR(settings_look_deg(&s), 120.0, 1e-4);
}

static void test_row_at(void)
{
    int r;

    CHECK_EQ_INT(settings_row_at(SETTINGS_ROW_Y0 - 1), -1);
    CHECK_EQ_INT(settings_row_at(0), -1);
    for (r = 0; r < SETTINGS_ROWS; r++) {
        CHECK_EQ_INT(settings_row_at(ROW_TOP(r)), r);
        CHECK_EQ_INT(settings_row_at(ROW_TOP(r) + SETTINGS_ROW_H - 1), r);
    }
    CHECK_EQ_INT(settings_row_at(ROW_TOP(SETTINGS_ROWS)), -1);
    CHECK_EQ_INT(settings_row_at(239), -1);
    /* Every row fits above the hint line. */
    CHECK_EQ_INT(ROW_TOP(SETTINGS_ROWS) <= SETTINGS_HINT_Y, 1);
}

/* Step row r by `by`, `times` times: the value after, and in *changed how many
 * steps changed it. */
static int stepped(Settings *s, int r, int by, int times, int *changed)
{
    int i;

    s->row = r;
    *changed = 0;
    for (i = 0; i < times; i++)
        *changed += settings_step(s, by);
    switch (r) {
    case SETTINGS_VIEW: return s->view;
    case SETTINGS_MUSIC: return s->music;
    case SETTINGS_SOUND: return s->sound;
    case SETTINGS_LOOK: return s->look;
    case SETTINGS_FPS: return s->fps;
    default: return s->invert;
    }
}

static void test_step(void)
{
    Settings s;
    int n;

    settings_init(&s);
    CHECK_EQ_INT(stepped(&s, SETTINGS_VIEW, 1, 20, &n), STREAM_VIEW_MAX);
    CHECK_EQ_INT(n, STREAM_VIEW_MAX - STREAM_VIEW_DEFAULT);
    CHECK_EQ_INT(stepped(&s, SETTINGS_VIEW, -1, 20, &n), STREAM_VIEW_MIN);
    CHECK_EQ_INT(n, STREAM_VIEW_MAX - STREAM_VIEW_MIN);
    CHECK_EQ_INT(stepped(&s, SETTINGS_MUSIC, -1, 3, &n), SETTINGS_VOLUME_MAX - 3);
    CHECK_EQ_INT(stepped(&s, SETTINGS_MUSIC, -1, 30, &n), 0);
    CHECK_EQ_INT(n, SETTINGS_VOLUME_MAX - 3);
    CHECK_EQ_INT(stepped(&s, SETTINGS_MUSIC, 1, 30, &n), SETTINGS_VOLUME_MAX);
    CHECK_EQ_INT(s.sound, SETTINGS_VOLUME_MAX); /* the music's row only */
    CHECK_EQ_INT(stepped(&s, SETTINGS_SOUND, -1, 4, &n), SETTINGS_VOLUME_MAX - 4);
    CHECK_EQ_INT(s.music, SETTINGS_VOLUME_MAX);
    CHECK_EQ_INT(stepped(&s, SETTINGS_LOOK, -1, 30, &n), SETTINGS_LOOK_MIN);
    CHECK_EQ_INT(n, SETTINGS_LOOK_DEFAULT - SETTINGS_LOOK_MIN);
    CHECK_EQ_INT(stepped(&s, SETTINGS_LOOK, 1, 30, &n), SETTINGS_LOOK_MAX);
    /* An ON/OFF row flips either way. */
    CHECK_EQ_INT(stepped(&s, SETTINGS_FPS, 1, 1, &n), 0);
    CHECK_EQ_INT(stepped(&s, SETTINGS_FPS, -1, 1, &n), 1);
    CHECK_EQ_INT(stepped(&s, SETTINGS_FPS, 0, 1, &n), 1);
    CHECK_EQ_INT(n, 0);
    CHECK_EQ_INT(stepped(&s, SETTINGS_INVERT, 1, 3, &n), 1);
    CHECK_EQ_INT(n, 3);
    CHECK_EQ_INT(s.fps, 1);
    /* CONTROLS has nothing to step. */
    s.row = SETTINGS_CONTROLS;
    CHECK_EQ_INT(settings_step(&s, 1) || settings_step(&s, -1) || s.controls, 0);
}

static void test_move_press(void)
{
    Settings s;
    int i;

    settings_init(&s);
    settings_move(&s, -1);
    CHECK_EQ_INT(s.row, 0);
    for (i = 1; i < SETTINGS_ROWS; i++) {
        settings_move(&s, 1);
        CHECK_EQ_INT(s.row, i);
    }
    settings_move(&s, 1);
    CHECK_EQ_INT(s.row, SETTINGS_CONTROLS);
    settings_move(&s, -2);
    CHECK_EQ_INT(s.row, SETTINGS_CONTROLS - 2);

    s.row = SETTINGS_VIEW;
    CHECK_EQ_INT(settings_press(&s), 0);
    CHECK_EQ_INT(s.view, STREAM_VIEW_DEFAULT);
    s.row = SETTINGS_FPS;
    CHECK_EQ_INT(settings_press(&s), 1);
    CHECK_EQ_INT(s.fps, 0);
    s.row = SETTINGS_INVERT;
    CHECK_EQ_INT(settings_press(&s), 1);
    CHECK_EQ_INT(s.invert, 1);
    s.row = SETTINGS_CONTROLS;
    CHECK_EQ_INT(settings_press(&s), 0);
    CHECK_EQ_INT(s.controls, 1);
    /* With the controls page up the list neither moves nor presses. */
    settings_move(&s, -1);
    CHECK_EQ_INT(s.row, SETTINGS_CONTROLS);
    CHECK_EQ_INT(settings_press(&s) || !s.controls, 0);

    /* SELECT shuts the screen and the page; it opens on the list. */
    s.open = true;
    settings_toggle(&s);
    CHECK_EQ_INT(s.open || s.controls, 0);
    s.controls = true;
    settings_toggle(&s);
    CHECK_EQ_INT(s.open && !s.controls, 1);
}

static void test_touch(void)
{
    Settings s;
    int mid = SETTINGS_LESS_X + SETTINGS_ARROW_W + 4; /* the value, between the boxes */

    settings_init(&s);
    /* A name only chooses its row. */
    CHECK_EQ_INT(settings_touch(&s, SETTINGS_LABEL_X, ROW_TOP(SETTINGS_SOUND) + 3), 0);
    CHECK_EQ_INT(s.row, SETTINGS_SOUND);
    CHECK_EQ_INT(s.sound, SETTINGS_VOLUME_MAX);
    /* The left box steps down, the right one up, on the row touched. */
    CHECK_EQ_INT(settings_touch(&s, SETTINGS_LESS_X, ROW_TOP(SETTINGS_MUSIC)), 1);
    CHECK_EQ_INT(s.row == SETTINGS_MUSIC && s.music == SETTINGS_VOLUME_MAX - 1, 1);
    CHECK_EQ_INT(settings_touch(&s, SETTINGS_LESS_X + SETTINGS_ARROW_W - 1,
                                ROW_TOP(SETTINGS_MUSIC) + SETTINGS_ROW_H - 1), 1);
    CHECK_EQ_INT(s.music, SETTINGS_VOLUME_MAX - 2);
    CHECK_EQ_INT(settings_touch(&s, SETTINGS_MORE_X, ROW_TOP(SETTINGS_LOOK) + 5), 1);
    CHECK_EQ_INT(s.row == SETTINGS_LOOK && s.look == SETTINGS_LOOK_DEFAULT + 1, 1);
    CHECK_EQ_INT(settings_touch(&s, 319, ROW_TOP(SETTINGS_VIEW) + 5), 1);
    CHECK_EQ_INT(s.view, STREAM_VIEW_DEFAULT + 1);
    /* The value of a number row does nothing; of an ON/OFF row, flips it. */
    CHECK_EQ_INT(settings_touch(&s, mid, ROW_TOP(SETTINGS_VIEW) + 5), 0);
    CHECK_EQ_INT(s.view, STREAM_VIEW_DEFAULT + 1);
    CHECK_EQ_INT(settings_touch(&s, mid, ROW_TOP(SETTINGS_FPS) + 5), 1);
    CHECK_EQ_INT(s.fps, 0);
    CHECK_EQ_INT(settings_touch(&s, SETTINGS_MORE_X - 1, ROW_TOP(SETTINGS_INVERT) + 5), 1);
    CHECK_EQ_INT(s.invert, 1);
    /* Outside the rows: nothing, the row stays. */
    CHECK_EQ_INT(settings_touch(&s, SETTINGS_MORE_X, 5), 0);
    CHECK_EQ_INT(settings_touch(&s, SETTINGS_LESS_X, 230), 0);
    CHECK_EQ_INT(s.row, SETTINGS_INVERT);
    /* CONTROLS anywhere on its row opens the page; any touch shuts it. */
    CHECK_EQ_INT(settings_touch(&s, SETTINGS_LABEL_X, ROW_TOP(SETTINGS_CONTROLS) + 2), 0);
    CHECK_EQ_INT(s.controls && s.row == SETTINGS_CONTROLS, 1);
    CHECK_EQ_INT(settings_touch(&s, SETTINGS_LESS_X, ROW_TOP(SETTINGS_MUSIC)), 0);
    CHECK_EQ_INT(s.controls, 0);
    CHECK_EQ_INT(s.music == SETTINGS_VOLUME_MAX - 2 && s.row == SETTINGS_CONTROLS, 1);
}

static void test_meaning(void)
{
    Settings s, t;
    SaveSettings kept;
    char text[8];

    settings_init(&s);
    s.look = SETTINGS_LOOK_MIN;
    CHECK_NEAR(settings_look_deg(&s), 56.0, 1e-4);
    s.look = SETTINGS_LOOK_MAX;
    CHECK_NEAR(settings_look_deg(&s), 200.0, 1e-4);
    s.music = 0;
    s.sound = 3;
    CHECK_NEAR(settings_music_gain(&s), 0.0, 1e-6);
    CHECK_NEAR(settings_sound_gain(&s), 0.3, 1e-6);
    s.music = SETTINGS_VOLUME_MAX;
    CHECK_NEAR(settings_music_gain(&s), 1.0, 1e-6);

    /* Kept and taken back whole; the world played last is left alone. */
    s.view = STREAM_VIEW_MIN;
    s.fps = false;
    s.invert = true;
    kept.last = 42;
    settings_keep(&s, &kept);
    CHECK_EQ_INT(kept.last, 42);
    settings_init(&t);
    settings_take(&t, &kept);
    CHECK_EQ_INT(t.view == s.view && t.music == s.music && t.sound == s.sound, 1);
    CHECK_EQ_INT(t.fps == s.fps && t.look == s.look && t.invert == s.invert, 1);

    settings_value_text(&s, SETTINGS_VIEW, text);
    CHECK_EQ_INT(text[0] == '0' + STREAM_VIEW_MIN && text[1] == '\0', 1);
    settings_value_text(&s, SETTINGS_MUSIC, text);
    CHECK_EQ_INT(strcmp(text, "10"), 0);
    settings_value_text(&s, SETTINGS_SOUND, text);
    CHECK_EQ_INT(strcmp(text, "3"), 0);
    settings_value_text(&s, SETTINGS_FPS, text);
    CHECK_EQ_INT(strcmp(text, "OFF"), 0);
    settings_value_text(&s, SETTINGS_INVERT, text);
    CHECK_EQ_INT(strcmp(text, "ON"), 0);
    settings_value_text(&s, SETTINGS_CONTROLS, text);
    CHECK_EQ_INT(strcmp(text, "OPEN"), 0);
    s.music = 0;
    settings_value_text(&s, SETTINGS_MUSIC, text);
    CHECK_EQ_INT(strcmp(text, "0"), 0);
}

void test_settings(void)
{
    test_init();
    test_row_at();
    test_step();
    test_move_press();
    test_touch();
    test_meaning();
}
