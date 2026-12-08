#ifndef NEWWORLD_H
#define NEWWORLD_H

#include <stdbool.h>
#include <stdint.h>

#include "gamemode.h"
#include "settings.h"

/* The new-world screen (roadmap row 2-03), on the bottom screen when the
 * game starts, before any ground is made: the new world's seed (seed.h),
 * random at first, and its buttons. RANDOM (or X) rolls a new random seed,
 * TYPE (or Y) opens the 3DS keyboard to type one, and PLAY (or A) makes the
 * world from the seed shown and starts it. Pure C, no 3DS calls, so the PC
 * tests can run it.
 *
 * Row 5-01: MODE (or L) steps the game mode, SURVIVAL or CREATIVE, and
 * DEATH (or R) the death rule, NORMAL, KEEP ITEMS or ONE CHANCE
 * (gamemode.h). The death rule is asked for survival only: with CREATIVE
 * its button is gone and grey words in its place say a creative world is
 * never hurt.
 *
 * Reached from the world list (roadmap row 2-05, worldlist.h), a small
 * BACK button (or B) in the top-right corner goes back to it. Without it
 * (no worlds saved yet) the screen has no BACK.
 *
 * Bottom-screen points are as the touch screen reports them: x 0..319 from
 * the left, y 0..239 from the top. */

/* Where the words go (each line centred). */
#define NEWWORLD_TITLE_Y 32 /* "NEW WORLD", 3 times the font's size */
#define NEWWORLD_LABEL_Y 60 /* "SEED", twice the size, like the rest */
#define NEWWORLD_SEED_Y 78  /* the seed, gold */

/* The buttons, NEWWORLD_BUTTON_H tall: RANDOM and TYPE side by side,
 * NEWWORLD_HALF_W wide; MODE, DEATH and PLAY one above the other,
 * NEWWORLD_BUTTON_W wide from column NEWWORLD_BUTTON_X. Each button's words
 * sit in its middle. A touch anywhere on a button presses it. */
#define NEWWORLD_BUTTON_X 20
#define NEWWORLD_BUTTON_W 280
#define NEWWORLD_BUTTON_H 28
#define NEWWORLD_HALF_W 136
#define NEWWORLD_RANDOM_Y 100 /* "X  RANDOM", from NEWWORLD_BUTTON_X */
#define NEWWORLD_TYPE_X 164
#define NEWWORLD_TYPE_Y 100   /* "Y  TYPE" */
#define NEWWORLD_MODE_Y 134   /* "L  MODE  SURVIVAL" or "L  MODE  CREATIVE" */
#define NEWWORLD_DEATH_Y 168  /* "R  DEATH  NORMAL" and so on, survival only */
#define NEWWORLD_PLAY_Y 204   /* "A  PLAY" */
#define NEWWORLD_CREATIVE_NOTE "NEVER HURT IN CREATIVE" /* in DEATH's place */

/* BACK: "B  BACK", grey, only when reached from the world list. */
#define NEWWORLD_BACK_X 222
#define NEWWORLD_BACK_Y 4
#define NEWWORLD_BACK_W 94
#define NEWWORLD_BACK_H 24

/* The colours: the settings screen's background and gold (settings.h), grey
 * buttons and a blue PLAY button. */
/* MECH-1/27, survival only: two boxes left of BACK, drawn in the small size:
 * "UP DIFF NORMAL" (mech_rules.h, D-pad up or a tap steps it) and
 * "RULES MWD" (D-pad down or a tap steps the eight sets of rules; M monsters, W weather,
 * D day cycle, each a "-" when off). */
#define NEWWORLD_DIFF_X 50 /* right of SHOW FPS's box (fps.h) */
#define NEWWORLD_DIFF_W 104
#define NEWWORLD_RULES_X 156
#define NEWWORLD_RULES_W 62
#define NEWWORLD_MECH_Y 4
#define NEWWORLD_MECH_H 24

#define NEWWORLD_BG_R SETTINGS_BG_R
#define NEWWORLD_BG_G SETTINGS_BG_G
#define NEWWORLD_BG_B SETTINGS_BG_B
#define NEWWORLD_BUTTON_R 64
#define NEWWORLD_BUTTON_G 72
#define NEWWORLD_BUTTON_B 92
#define NEWWORLD_PLAY_R 60
#define NEWWORLD_PLAY_G 110
#define NEWWORLD_PLAY_B 190
#define NEWWORLD_GREY 200 /* "SEED" and the creative note */

typedef enum {
    NEWWORLD_NONE,   /* no button there */
    NEWWORLD_RANDOM, /* roll a new random seed */
    NEWWORLD_TYPE,   /* type a seed */
    NEWWORLD_PLAY,   /* make the world and start */
    NEWWORLD_BACK,   /* back to the world list */
    NEWWORLD_MODE,   /* the next game mode */
    NEWWORLD_DEATH,  /* the next death rule (survival only) */
    NEWWORLD_DIFF,   /* MECH-1: the next difficulty (survival only) */
    NEWWORLD_RULES   /* MECH-27: the next set of rules (survival only) */
} NewWorldButton;

/* The button at (x, y), or NEWWORLD_NONE; back: BACK is shown; mode: the
 * game mode shown (DEATH is there for GAMEMODE_SURVIVAL only). */
NewWorldButton newworld_button_at(int x, int y, bool back, GameMode mode);

/* Draw the new-world screen over the whole of the bottom screen's picture:
 * BGR8, w x h seen (320 x 240), kept the way fb_put_bgr8() describes. The
 * settings screen's background; "NEW WORLD"; "SEED"; the seed written out
 * (seed_to_text()) in gold; the buttons with their words in white, MODE and
 * DEATH naming rules' mode and death rule (gamemode_word(), death_word());
 * with a creative mode the grey note in DEATH's place. back: the BACK
 * button too. */
void newworld_draw_bgr8(unsigned char *buf, int w, int h, uint32_t seed, const GameRules *rules,
                        bool back);

#endif
