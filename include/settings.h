#ifndef SETTINGS_H
#define SETTINGS_H

#include <stdbool.h>

#include "save.h"
#include "stream.h"

/* The settings screen (roadmap rows 2-02 and 7-02). SELECT opens and
 * closes it on the bottom screen; while it is open the player stands still
 * but the world keeps being made and drawn, so a change shows on the top
 * screen at once. It is a list of rows, one setting each:
 *
 *   VIEW DISTANCE  chunks drawn out from the player's (STREAM_VIEW_MIN ..
 *                  STREAM_VIEW_MAX, stream.h)
 *   MUSIC          the music's volume, 0 (off) .. SETTINGS_VOLUME_MAX
 *   SOUNDS         the sound effects' volume, the same
 *   SHOW FPS       the frame counter in the bottom screen's corner
 *   LOOK SPEED     how fast the camera turns, 1 .. 10 (settings_look_deg())
 *   INVERT LOOK    looking up and down the other way round
 *   CONTROLS       opens a page of what each button does
 *
 * Each row's value has an arrow box either side: the left one takes a
 * step down, the right one a step up (an ON/OFF row flips). A tap on a row
 * chooses it; the D-pad's up and down choose too, its left and right step
 * the chosen row, A flips an ON/OFF row or opens CONTROLS, B shuts the
 * controls page. The choices are kept on the SD card with the game's saves
 * (settings.dat, save.h). Pure C, no 3DS calls, so the PC tests run it.
 *
 * Bottom-screen points are as the touch screen reports them: x 0..319 from
 * the left, y 0..239 from the top. */

enum {
    SETTINGS_VIEW,
    SETTINGS_MUSIC,
    SETTINGS_SOUND,
    SETTINGS_FPS,
    SETTINGS_LOOK,
    SETTINGS_INVERT,
    SETTINGS_CONTROLS,
    SETTINGS_ROWS
};

#define SETTINGS_VOLUME_MAX SAVE_VOLUME_MAX
#define SETTINGS_LOOK_MIN SAVE_LOOK_MIN
#define SETTINGS_LOOK_MAX SAVE_LOOK_MAX
#define SETTINGS_LOOK_DEFAULT SAVE_LOOK_DEFAULT /* 120 degrees a second, as before row 7-02 */

/* Where the rows go: row i takes y ROW_Y0 + i * ROW_H .. that + ROW_H - 1. */
#define SETTINGS_TITLE_Y 8  /* "SETTINGS" or "CONTROLS", twice the font's size */
#define SETTINGS_ROW_Y0 30
#define SETTINGS_ROW_H 26
#define SETTINGS_LABEL_X 10 /* each row's name */
#define SETTINGS_LESS_X 172 /* the left arrow box, ARROW_W wide */
#define SETTINGS_MORE_X 288 /* the right arrow box, to the screen's edge */
#define SETTINGS_ARROW_W 32
#define SETTINGS_VALUE_X 246 /* the value's middle column, between the boxes */
#define SETTINGS_HINT_Y 218  /* "SELECT TO CLOSE" */

/* The controls page: one line a button, its name at LABEL_X, what it does
 * at KEY_ACTION_X. */
#define SETTINGS_KEY_Y0 34
#define SETTINGS_KEY_H 20
#define SETTINGS_KEY_ACTION_X 150

#define SETTINGS_BG_R 36
#define SETTINGS_BG_G 40
#define SETTINGS_BG_B 52
#define SETTINGS_ROW_R 56 /* the chosen row's background */
#define SETTINGS_ROW_G 62
#define SETTINGS_ROW_B 80
#define SETTINGS_GOLD_R 240 /* the chosen row's name and value */
#define SETTINGS_GOLD_G 200
#define SETTINGS_GOLD_B 60

typedef struct {
    bool open;      /* the settings screen is up */
    bool controls;  /* the controls page is up over it */
    int row;        /* the chosen row, SETTINGS_VIEW .. SETTINGS_CONTROLS */
    int view;       /* STREAM_VIEW_MIN .. STREAM_VIEW_MAX */
    int music;      /* 0 .. SETTINGS_VOLUME_MAX */
    int sound;      /* 0 .. SETTINGS_VOLUME_MAX */
    bool fps;       /* show the frame counter */
    int look;       /* SETTINGS_LOOK_MIN .. SETTINGS_LOOK_MAX */
    bool invert;    /* up looks down */
} Settings;

/* Closed, the first row chosen, view distance STREAM_VIEW_DEFAULT, both
 * volumes full, the frame counter shown, look speed SETTINGS_LOOK_DEFAULT,
 * not inverted. */
void settings_init(Settings *s);

/* The row at screen row y, or -1 for none. */
int settings_row_at(int y);

/* A touch beginning at (x, y). With the controls page up it shuts it.
 * Otherwise a row's arrow box steps it (down on the left, up on the
 * right), its value flips an ON/OFF row, and CONTROLS opens the page;
 * any of these chooses the row. True if a setting changed. */
bool settings_touch(Settings *s, int x, int y);

/* The chosen row one step down (by -1) or up (by 1), never past its ends;
 * an ON/OFF row flips. True if a setting changed. */
bool settings_step(Settings *s, int by);

/* Choose the row by rows further down the list (up for negative), never
 * past the first or last. Nothing while the controls page is up. */
void settings_move(Settings *s, int by);

/* A: flips an ON/OFF row, opens the controls page on CONTROLS. True if a
 * setting changed. */
bool settings_press(Settings *s);

/* SELECT: open or close the screen; it always opens on the list. */
void settings_toggle(Settings *s);

/* What the settings mean for the game. */
float settings_look_deg(const Settings *s); /* degrees a second at full turn */
float settings_music_gain(const Settings *s); /* 0 .. 1 */
float settings_sound_gain(const Settings *s); /* 0 .. 1 */

/* Copy the settings into what settings.dat keeps (its last stays), and
 * back from it. */
void settings_keep(const Settings *s, SaveSettings *kept);
void settings_take(Settings *s, const SaveSettings *kept);

/* The value row r shows, in words ("3", "ON", "OPEN"), into text, which
 * holds 8 characters. */
void settings_value_text(const Settings *s, int r, char *text);

/* Draw the settings screen (or the controls page) over the whole of the
 * bottom screen's picture: BGR8, w x h seen (320 x 240), kept the way
 * fb_put_bgr8() describes (settings_draw.c). */
void settings_draw_bgr8(unsigned char *buf, int w, int h, const Settings *s);

#endif
