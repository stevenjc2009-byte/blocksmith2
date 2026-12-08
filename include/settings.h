#ifndef SETTINGS_H
#define SETTINGS_H

#include <stdbool.h>
#include <stdint.h>

#include "keymap.h"
#include "outfit.h"
#include "photo.h"
#include "save.h"
#include "stats.h"
#include "stream.h"
#include "texpack.h"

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
 *   NEW 3DS SPEED  a New 3DS's CPU at 804 MHz with its L2 cache (row
 *                  7-13, n3ds.h); on an old 3DS greyed, N/A (fxi-), and
 *                  it cannot be changed
 *   OVERLAP        OPT-3: the CPU makes the next frame while the GPU draws
 *                  this one (gpu.h's gpu_overlap()); off out of the box
 *   CONTROLS       opens a page of what each button does, where the
 *                  buttons can be changed (row 7-03, below)
 *   STATS          opens a page of the open world's stats (row 7-06,
 *                  stats.h, below)
 *   TEXTURES       opens a page of the texture packs on the SD card
 *                  (row 7-12, texpack.h, below)
 *   CHARACTER      opens a page where the player's look is picked (row
 *                  7-09, outfit.h, below)
 *
 * Each row's value has an arrow box either side: the left one takes a
 * step down, the right one a step up (an ON/OFF row flips). A tap on a row
 * chooses it; the D-pad's up and down choose too, its left and right step
 * the chosen row, A flips an ON/OFF row or opens CONTROLS, STATS or
 * TEXTURES, B shuts the page, Y (or the PHOTO box) asks for photo mode
 * (row 7-11, photo.h). The choices are kept on the SD card with the
 * game's saves (settings.dat, save.h). Pure C, no 3DS calls, so the PC tests run it.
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
    SETTINGS_SPEED, /* row 7-13 */
    SETTINGS_OVERLAP, /* OPT-3 */
    SETTINGS_CONTROLS,
    SETTINGS_STATS,    /* row 7-06 */
    SETTINGS_TEXTURES, /* row 7-12 */
    SETTINGS_OUTFIT,   /* row 7-09: CHARACTER */
    SETTINGS_ROWS
};

#define SETTINGS_VOLUME_MAX SAVE_VOLUME_MAX
#define SETTINGS_LOOK_MIN SAVE_LOOK_MIN
#define SETTINGS_LOOK_MAX SAVE_LOOK_MAX
#define SETTINGS_LOOK_DEFAULT SAVE_LOOK_DEFAULT /* 120 degrees a second, as before row 7-02 */

/* Where the rows go: row i takes y ROW_Y0 + i * ROW_H .. that + ROW_H - 1. */
#define SETTINGS_TITLE_Y 8  /* "SETTINGS" or "CONTROLS", twice the font's size */
#define SETTINGS_ROW_Y0 26
#define SETTINGS_ROW_H 16 /* OPT-3: 12 rows end at 218, above the hint; the words are 14 high */
#define SETTINGS_LABEL_X 10 /* each row's name */
#define SETTINGS_LESS_X 172 /* the left arrow box, ARROW_W wide */
#define SETTINGS_MORE_X 288 /* the right arrow box, to the screen's edge */
#define SETTINGS_ARROW_W 32
#define SETTINGS_VALUE_X 246 /* the value's middle column, between the boxes */
#define SETTINGS_HINT_Y 222  /* "SELECT TO CLOSE" */
#define SETTINGS_TEXT 16     /* settings_value_text()'s room, its 0 included */

/* The controls page (row 7-03): a row for each action that can be given
 * a button (keymap.h), its name at LABEL_X and its button at KEY_BUTTON_X,
 * then RESET ALL; row i takes y KEY_Y0 + i * KEY_H .. that + KEY_H - 1.
 * Under them a line of the buttons that never move, then the hint. */
#define SETTINGS_KEY_ROWS (KEYMAP_ACTIONS + 1)
#define SETTINGS_KEY_RESET KEYMAP_ACTIONS /* the RESET ALL row */
#define SETTINGS_KEY_Y0 32
#define SETTINGS_KEY_H 15 /* row 7-13: 11 rows end at 196, above FIXED_Y; the text is 14 high */
#define SETTINGS_KEY_BUTTON_X 186
#define SETTINGS_FIXED_Y 200 /* "PAD WALK ...", the font's own size */

/* The stats page (row 7-06): each stat's name at LABEL_X and its value
 * ending at STATS_VALUE_X, a row each from STATS_Y0, STATS_H apart (the
 * text 2 lower); NO WORLD OPEN at STATS_NONE_Y with no world's stats. A B
 * or a tap below its title shuts it. R, or a tap on its title (above
 * STATS_Y0), turns the page: MECH-24 made 18 stats and 24 goals, more than a page holds, so
 * each has two (STATS_PER_PAGE stats on the first, then the rest; ACHIEVE_PER_PAGE goals),
 * and R goes stats, more stats, achievements, more achievements, and round (settings_turn();
 * row 7-07, achieve_draw.h). */
#define SETTINGS_STATS_PER_PAGE 10
#define SETTINGS_STATS_Y0 30
#define SETTINGS_STATS_H 18
#define SETTINGS_STATS_VALUE_X 310
#define SETTINGS_STATS_NONE_Y 112

/* The textures page (row 7-12, settings_pack.c): BUILT-IN, each pack
 * found (texpack_list(), at most TEXPACK_MAX), then MAKE TEMPLATE; row i
 * takes y PACK_Y0 + i * PACK_H .. that + PACK_H - 1, ON ending at
 * PACK_ON_X on the pack in use. Under them what the last try did
 * (texpack_status_text()) at PACK_STATUS_Y, then the hint. D-pad Up and
 * Down or a tap choose a row; A or the tap uses it (MAKE TEMPLATE writes
 * the template); B or a tap off the rows shuts the page. Using a pack
 * changes the blocks' look at once. */
#define SETTINGS_PACK_Y0 28
#define SETTINGS_PACK_H 17 /* 10 rows end at 197 */
#define SETTINGS_PACK_ON_X 310
#define SETTINGS_PACK_STATUS_Y 201

/* What the textures page asks the game to do (Settings.pack_ask), done by
 * settings_pack_apply() on the next frame. */
enum {
    SETTINGS_PACK_NONE,
    SETTINGS_PACK_SCAN,     /* the page opened: look for packs again */
    SETTINGS_PACK_USE,      /* use Settings.pack */
    SETTINGS_PACK_TEMPLATE, /* write the template, then look again */
};

/* The character page (row 7-09, settings_outfit.c, outfit_draw.c): a row
 * for each part of the look (outfit.h), its name at LABEL_X, an arrow box
 * at OUTFIT_LESS_X and one at OUTFIT_MORE_X (OUTFIT_ARROW_W wide each) and
 * between them the choice: a swatch of its colour, or the hair style's
 * name. Row i takes y OUTFIT_Y0 + i * OUTFIT_H .. that + OUTFIT_H - 1. To
 * their right the figure as it will look, flat, front then back, each
 * 16 x 32 texels of OUTFIT_SCALE screen pixels from (OUTFIT_FIG_X,
 * OUTFIT_FIG_Y), the back OUTFIT_FIG_STEP further right. D-pad Up and Down
 * or a tap choose a row; Left and Right, A, or a tap on an arrow box or
 * the choice step it (round its list); B or a tap off the rows shuts the
 * page. A change shows on the figure at once. */
#define SETTINGS_OUTFIT_Y0 30
#define SETTINGS_OUTFIT_H 22 /* 7 rows end at 184 */
#define SETTINGS_OUTFIT_LESS_X 108
#define SETTINGS_OUTFIT_MORE_X 180
#define SETTINGS_OUTFIT_ARROW_W 24
#define SETTINGS_OUTFIT_FIG_X 212
#define SETTINGS_OUTFIT_FIG_Y 60
#define SETTINGS_OUTFIT_FIG_STEP 56
#define SETTINGS_OUTFIT_SCALE 3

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
    bool stats_page; /* the stats page is up over it (row 7-06) */
    bool goals;      /* ...turned over to the achievements (row 7-07) */
    bool more;       /* ...on its second page (MECH-24) */
    bool pack_page; /* the textures page is up over it (row 7-12) */
    int row;        /* the chosen row, SETTINGS_VIEW .. SETTINGS_TEXTURES */
    int view;       /* STREAM_VIEW_MIN .. view_max (STREAM_VIEW_MAX, up to _MAX_NEW with bigmem) */
    int music;      /* 0 .. SETTINGS_VOLUME_MAX */
    int sound;      /* 0 .. SETTINGS_VOLUME_MAX */
    bool fps;       /* show the frame counter */
    int look;       /* SETTINGS_LOOK_MIN .. SETTINGS_LOOK_MAX */
    bool invert;    /* up looks down */
    bool speed;     /* NEW 3DS SPEED (row 7-13) */
    bool overlap;   /* OPT-3: OVERLAP */
    bool new3ds;    /* a New 3DS: speed can be changed (settings_hardware()) */
    bool bigmem;    /* view-: the extended memory is there: view STREAM_VIEW_MAX_NEW */
    int view_max;   /* row 9-10: the longest view this run may use (n3ds_view_max()) */
    KeyMap keys;    /* each action's button (row 7-03) */
    int key_row;    /* the controls page's chosen row, 0 .. SETTINGS_KEY_RESET */
    bool waiting;   /* the chosen action waits for its new button */
    const Stats *stats; /* the open world's stats (row 7-06); NULL: no world */
    int camera;     /* row 7-08: the camera view, CAMVIEW_FIRST .. (camview.h) */
    /* Row 7-12, the textures page. */
    char pack[TEXPACK_NAME_SIZE]; /* the pack chosen, "" the game's own; kept */
    int pack_status; /* what the last try did (TEXPACK_BUILTIN ..) */
    int pack_ask;    /* SETTINGS_PACK_NONE .. */
    int pack_row;    /* the page's chosen row, 0 .. settings_pack_rows() - 1 */
    int pack_count;  /* packs found */
    char packs[TEXPACK_MAX][TEXPACK_NAME_SIZE];
    /* Row 7-09, the character page. */
    bool outfit_page;              /* it is up over the list */
    int outfit_row;                /* its chosen row, 0 .. OUTFIT_PARTS - 1 */
    uint8_t outfit[OUTFIT_PARTS];  /* the look chosen (outfit.h); kept */
    bool outfit_changed;           /* not yet painted (settings_outfit_apply()) */
    Photo photo; /* row 7-11: photo mode (photo.h) */
    uint8_t hints; /* FEAT-1: the first-time hints seen (hints.h); kept */
    bool more_page; /* v0.4.0: the MORE SETTINGS page is up over the list */
    int more_row;   /* its chosen row, 0 .. SETTINGS_MORE_ROWS - 1 */
    bool big_text;  /* FEAT-2: LARGE TEXT (font_hud()); kept */
    int fov;        /* FEAT-11: FIELD OF VIEW, SETTINGS_FOV_MIN .. _MAX degrees; kept */
    int dead;       /* FEAT-3: the C-stick's DEAD ZONE, SETTINGS_DEAD_MIN .. _MAX (look.h); kept */
} Settings;

/* Closed, the first row chosen, view distance STREAM_VIEW_DEFAULT, both
 * volumes full, the frame counter shown, look speed SETTINGS_LOOK_DEFAULT,
 * not inverted, NEW 3DS SPEED on (an old 3DS until settings_hardware()
 * says), OVERLAP off, the buttons as out of the box, no world's stats, first person
 * (row 7-08), the game's own textures, no packs found yet (row 7-12),
 * the look out of the box (row 7-09). */
void settings_init(Settings *s);

/* The row at screen row y, or -1 for none. */
int settings_row_at(int y);

/* A touch beginning at (x, y). With the controls page up it is
 * settings_key_touch()'s; with the stats page up a tap on its title
 * turns it over (row 7-07) and one below shuts it; with the textures page
 * up it is settings_pack_touch()'s (row 7-12). Otherwise
 * a row's arrow box steps it (down on the left, up on the right), its value flips an ON/OFF row, and CONTROLS, STATS or TEXTURES opens its
 * page; any of these chooses the row. True if a setting changed. */
bool settings_touch(Settings *s, int x, int y);

/* The chosen row one step down (by -1) or up (by 1), never past its ends;
 * an ON/OFF row flips (NEW 3DS SPEED only on a New 3DS). Nothing while a
 * page is up. True if a setting changed. */
bool settings_step(Settings *s, int by);

/* Choose the row by rows further down the list (up for negative), never
 * past the first or last. Nothing while a page is up. */
void settings_move(Settings *s, int by);

/* A: flips an ON/OFF row, opens the controls page on CONTROLS, the stats
 * page on STATS, the textures page on TEXTURES. Nothing while a page is
 * up. True if a setting changed. */
bool settings_press(Settings *s);

/* SELECT: open or close the screen; it always opens on the list (both
 * pages shut; the stats page, when next opened, on its stats). */
void settings_toggle(Settings *s);

/* Row 7-03, the controls page (settings_keys.c). The buttons pressed this
 * frame (key bits, keymap.h) as they are. While an action waits, the first
 * of the twelve buttons pressed becomes its button (an action that had it
 * takes the old one). Otherwise D-pad Up and Down choose a row, A starts
 * the chosen action waiting or, on RESET ALL, puts every button back, and
 * B shuts the page. With the stats page up (row 7-06) B shuts that, R
 * turns it over to the achievements and back (row 7-07), and nothing else
 * happens; with the textures page up (row 7-12) the keys are
 * settings_pack_key()'s. True if a button changed. */
bool settings_key(Settings *s, uint32_t down);

/* The stats page turns (MECH-24): stats, more stats, achievements, more achievements, stats. */
void settings_turn(Settings *s);

/* A touch on the controls page: while an action waits it only stops the
 * wait; on an action's row it chooses it and starts it waiting; on RESET
 * ALL, every button back; anywhere else shuts the page. True if a button
 * changed. */
bool settings_key_touch(Settings *s, int x, int y);

/* The controls page's row at screen row y, or -1 for none. */
int settings_key_row_at(int y);

/* Row 7-12, the textures page (settings_pack.c). Its rows: BUILT-IN,
 * the packs found, MAKE TEMPLATE. */
int settings_pack_rows(const Settings *s);
int settings_pack_row_at(const Settings *s, int y); /* -1 for none */
/* Open the page on the pack in use (asking for a look for packs first). */
void settings_pack_open(Settings *s);
/* The page's buttons (key bits, keymap.h) and touches, as above. */
void settings_pack_key(Settings *s, uint32_t down);
void settings_pack_touch(Settings *s, int x, int y);
/* Row r's words, capital letters, into text (TEXPACK_NAME_SIZE). */
void settings_pack_row_text(const Settings *s, int r, char *text);
/* Row r is the pack in use. */
bool settings_pack_in_use(const Settings *s, int r);
/* The packs under root into packs and pack_count. */
void settings_pack_scan(Settings *s, const char *root);
/* Do what pack_ask asks, with the packs under root, then ask nothing:
 * look for packs again, build atlas (BLOCKTEX_SIZE square) with the chosen
 * pack (texpack_build()) and the look chosen over it (row 7-09,
 * settings_outfit_paint()), or write the template. pack_status says how it
 * went. True if atlas changed and must go to the GPU again. */
bool settings_pack_apply(Settings *s, const char *root, uint32_t *atlas);

/* Row 7-09, the character page (settings_outfit.c). */
int settings_outfit_row_at(int y); /* -1 for none */
void settings_outfit_open(Settings *s);
/* The page's buttons (key bits, keymap.h) and touches, as above. True if
 * the look changed. */
bool settings_outfit_key(Settings *s, uint32_t down);
bool settings_outfit_touch(Settings *s, int x, int y);
/* Paint the look chosen into atlas's skin tiles (skin_paint()), over
 * whatever a texture pack put there: the player's look always wins. */
void settings_outfit_paint(const Settings *s, uint32_t *atlas);
/* If the look changed since it was last painted: paint it, and true (atlas
 * must go to the GPU again). */
bool settings_outfit_apply(Settings *s, uint32_t *atlas);
/* The page (outfit_draw.c), as settings_draw_bgr8() draws the rest. */
void settings_outfit_draw_bgr8(unsigned char *buf, int w, int h, const Settings *s);

/* Row 7-11, photo mode (photo.h). Y on the list, or a tap on its PHOTO
 * box, asks for it (nothing with a page up); settings_photo_step() starts
 * it on the next frame, the screen shut. */
void settings_photo(Settings *s);

/* SELECT: ends photo mode if it is up; else settings_toggle(). */
void settings_select(Settings *s);

/* Each frame while playing, before anything else: asked for and the player
 * alive, the screen shuts and photo mode starts with its camera at at;
 * EXIT tapped or the player dead (dead), it ends. True while it is up. */
bool settings_photo_step(Settings *s, const Camera *at, bool dead);

/* What the settings mean for the game. */
float settings_look_deg(const Settings *s); /* degrees a second at full turn */
float settings_music_gain(const Settings *s); /* 0 .. 1 */
float settings_sound_gain(const Settings *s); /* 0 .. 1 */

/* Row 7-13: whether this is a New 3DS (n3ds_new()) into s, and the speed
 * as s has it to n3ds_speed() (which tells the system only when it
 * changes). Called at start-up and each frame the settings are open. True
 * if the system was told now. */
bool settings_hardware(Settings *s);

/* Copy the settings into what settings.dat keeps (its last stays), and
 * back from it (a pack name texpack_name_valid() turns down is not taken). */
void settings_keep(const Settings *s, SaveSettings *kept);
void settings_take(Settings *s, const SaveSettings *kept);

/* The value row r shows, in words ("3", "ON", "OPEN", "N/A"),
 * into text, which holds SETTINGS_TEXT characters. */
void settings_value_text(const Settings *s, int r, char *text);

/* Draw the settings screen (or the controls, stats or textures page) over the whole of the
 * bottom screen's picture: BGR8, w x h seen (320 x 240), kept the way
 * fb_put_bgr8() describes (settings_draw.c). */
void settings_draw_bgr8(unsigned char *buf, int w, int h, const Settings *s);

/* v0.4.0, the MORE SETTINGS page (settings_more.c): R on the list, or a
 * tap on its R MORE tab (left of the title, as the PHOTO box is right of
 * it), opens it. Its rows are laid out as the list's (SETTINGS_ROW_Y0 ..,
 * the arrow boxes), the chosen one gold; D-pad Up and Down or a tap
 * choose a row; Left and Right, A, or a tap on an arrow box change it; B,
 * R or a tap off the rows go back to the list. The choices are kept in
 * prefs.dat (save_prefs.h). */
enum {
    SETTINGS_MORE_TEXT, /* FEAT-2: LARGE TEXT */
    SETTINGS_MORE_FOV,  /* FEAT-11: FIELD OF VIEW */
    SETTINGS_MORE_DEAD, /* FEAT-3: DEAD ZONE */
    SETTINGS_MORE_ROWS
};
/* FEAT-3: how far the C-stick (a New 3DS's) is pushed before it turns the
 * view, SETTINGS_DEAD_STEP a step; LOOK_STICK_DEAD out of the box, as
 * before. An Old 3DS has no C-stick: its row shows "--" and does not move. */
#define SETTINGS_DEAD_MIN 5
#define SETTINGS_DEAD_MAX 45
#define SETTINGS_DEAD_STEP 5
#define SETTINGS_DEAD_DEFAULT 15
/* FEAT-11: the view's height in degrees, SETTINGS_FOV_STEP a step. A wider
 * view shows (and draws) more chunks, so an Old 3DS goes no wider than
 * SETTINGS_FOV_OLD_MAX: a wider choice kept from a New 3DS is used as that. */
#define SETTINGS_FOV_MIN 60
#define SETTINGS_FOV_MAX 90
#define SETTINGS_FOV_OLD_MAX 70
#define SETTINGS_FOV_STEP 5
#define SETTINGS_FOV_DEFAULT 60 /* as before FEAT-11 */
/* The FIELD OF VIEW this 3DS uses, in degrees and as the fovy radians mat4_persp_tilt() takes. */
int settings_fov_used(const Settings *s);
float settings_fov_rad(const Settings *s);
#define SETTINGS_MORE_TAB_X 50 /* right of SHOW FPS's box (fps.h) */
#define SETTINGS_MORE_TAB_Y 4
#define SETTINGS_MORE_TAB_W 60
#define SETTINGS_MORE_TAB_H 22
bool settings_more_tab_hit(int x, int y);
void settings_more_open(Settings *s);
/* The page's buttons (key bits, keymap.h) and touches: true if a kept
 * choice changed. */
bool settings_more_key(Settings *s, uint32_t down);
bool settings_more_touch(Settings *s, int x, int y);
/* Row r's value ("ON", "75") into text (SETTINGS_TEXT). */
void settings_more_value_text(const Settings *s, int r, char *text);

#endif
