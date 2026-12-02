#ifndef BOTTOM_DIRTY_H
#define BOTTOM_DIRTY_H

#include <stdbool.h>
#include <stdint.h>

#include "bottom.h"

/* OPT-7 (12-02): draw the bottom screen (bottom_draw_bgr8()) only when
 * something on it changed, not every frame. Pure C, so the PC tests run it.
 *
 * bottom_key() sums up what the plain screen shows (the hotbar, hearts,
 * food and experience, the compass's words and needle, the tabs, the chat,
 * the save message, the frame counter): the same key, the same picture.
 * Whatever else may move each frame (the settings, death or photo screen,
 * the bag, crafting grid, block picker, tools, a chest, a trade, the map
 * open, a drag) is "always": drawn every frame, as before.
 *
 * Both of the screen's pictures (libctru shows one while the next is
 * drawn) get each change: BOTTOM_DIRTY_BUFFERS frames drawn. And every
 * BOTTOM_DIRTY_REFRESH frames it is drawn anyway, a safety net for
 * anything the key misses. */

#define BOTTOM_DIRTY_BUFFERS 2
#define BOTTOM_DIRTY_REFRESH 30

typedef struct {
    uint32_t key;  /* the last frame's bottom_key() */
    bool have;     /* key holds one */
    int left;      /* frames still to draw */
    int quiet;     /* frames since the last drawn */
} BottomDirty;

/* What bottom_draw_bgr8(bp, msg, fps_shown) would show, as a number; and
 * *always: it shows something that may change every frame (above). */
uint32_t bottom_key(const BottomParts *bp, SaveUiMessage msg, int fps_shown, bool *always);

/* Nothing known: the next frames draw. */
void bottom_dirty_init(BottomDirty *d);

/* After a pause (the HOME Menu, the keyboard, the lid): both pictures
 * drawn again. */
void bottom_dirty_force(BottomDirty *d);

/* Draw the screen this frame? key and always from bottom_key(). */
bool bottom_dirty_step(BottomDirty *d, uint32_t key, bool always);

#endif
