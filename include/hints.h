#ifndef HINTS_H
#define HINTS_H

#include <stdbool.h>
#include <stdint.h>

/* FEAT-1 (v0.4.0): first-time hints. The first time a survival player
 * opens the bag, opens the crafting grid, gets a bed (sleeps, or sets one
 * in the day) or meets the night, a short hint shows on the top screen for
 * HINTS_SHOW_S seconds. Each is shown once: its bit in `seen` is set as it
 * shows, and the bits are kept in prefs.dat (save_prefs.h), so a hint never
 * comes back, in this world or the next. One hint at a time; another that
 * comes due while one shows waits its turn. The bed's hint comes when the
 * bed is got, not for one a loaded world already had. A creative world
 * shows none. Pure C, no 3DS calls, so the PC tests run it. */

enum { HINT_BAG, HINT_CRAFT, HINT_BED, HINT_NIGHT, HINT_COUNT };

#define HINTS_ALL ((1u << HINT_COUNT) - 1u) /* every hint seen */
#define HINTS_SHOW_S 6.0f
#define HINTS_NONE (-1)

/* Where the box goes on the top screen (400 x 240): its top at HINTS_Y,
 * HINTS_PAD round its two lines, HINTS_GAP between them; low, under the
 * crosshair and over the hand. */
#define HINTS_Y 178
#define HINTS_PAD 6
#define HINTS_GAP 3
#define HINTS_LINE 32 /* letters a line can hold at twice the font's size, with its end */

/* What is true this frame. */
typedef struct {
    bool survival; /* a survival world (hints show in no other) */
    bool bag;      /* the bag is open */
    bool craft;    /* the crafting grid is open */
    bool bed;      /* the player has a bed (Survival.bed) */
    bool night;    /* it is night (bed_night()) */
} HintsFrame;

typedef struct {
    int showing;  /* HINT_* on screen, HINTS_NONE for none */
    float left;   /* seconds it has left */
    bool started; /* a frame has been seen (had_bed is known) */
    bool had_bed; /* the player had a bed last frame */
} Hints;

void hints_init(Hints *h);

/* The game's one (game_loop.c steps it, frame.c draws it). */
Hints *hints_live(void);

/* dt seconds on, f this frame, seen the bits kept. True if a bit of seen
 * was set (a hint began: the settings should be kept). */
bool hints_step(Hints *h, uint8_t *seen, const HintsFrame *f, float dt);

/* Hint id's two lines, capital letters, each fitting HINTS_LINE. */
const char *hints_line(int id, int line);

/* The box with the hint showing, if one is, into the top screen's w x h
 * picture (BGR8, as fb_put_bgr8()). */
void hints_draw_bgr8(unsigned char *buf, int w, int h, const Hints *h_);

#endif
