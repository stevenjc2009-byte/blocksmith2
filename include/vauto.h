#ifndef VAUTO_H
#define VAUTO_H

#include <stdbool.h>
#include <stdint.h>

#include "fps.h"

/* IMP-1: the view distance steps down by itself when the frames stay late.
 * Pure C, no 3DS calls, so the PC tests can run it.
 *
 * The player's own setting (Settings.view) is never touched: this keeps a
 * number of steps `down` and the view the game uses is the setting minus
 * them (never under STREAM_VIEW_MIN). If the player changes the setting,
 * the steps are forgotten, so the game never fights them.
 *
 * Times are 3DS system ticks (fps.h). A frame is late when it took
 * VAUTO_LATE_REFRESHES screen refreshes' time or more (half a refresh
 * past the 30 frames a second's two). Frames are counted over windows of
 * VAUTO_WINDOW_TICKS; a window with more than half its frames late steps
 * the view down one. After a step, nothing is decided for VAUTO_SETTLE_TICKS
 * (the chunks past the new view are put away and the frames settle). Frames
 * while the world is loading (`loading`) or a gap longer than
 * VAUTO_GAP_TICKS (the lid shut, a menu) start the window afresh, so the
 * time spent loading never counts. At most VAUTO_STEPS_MAX steps in all.
 *
 * v0.4.0: the steps come back, one at a time and slowly. A window with at
 * most one frame in VAUTO_GOOD_SHARE late is a good one; `need` good
 * windows in a row (VAUTO_RESTORE_WINDOWS at first) take one step back up,
 * then the same settling time. A step down within VAUTO_FLAP_TICKS of a
 * step up means the step up was too soon: the next wait is twice as long,
 * up to VAUTO_RESTORE_MAX windows, so a place slow at one view and fine at
 * the next never flaps between them. A step up that holds for
 * VAUTO_FLAP_TICKS puts the wait back to VAUTO_RESTORE_WINDOWS. The view
 * never goes past the player's setting, nor under min_view. */

#define VAUTO_LATE_REFRESHES 5 /* in half refreshes: 2.5 refreshes (41.8 ms) */
#define VAUTO_WINDOW_TICKS (5u * FPS_TICKS_PER_SEC) /* five seconds */
#define VAUTO_SETTLE_TICKS (6u * FPS_TICKS_PER_SEC)
#define VAUTO_GAP_TICKS (FPS_TICKS_PER_SEC / 2) /* half a second */
#define VAUTO_STEPS_MAX 3
#define VAUTO_MIN_FRAMES 30 /* a window with fewer frames than this decides nothing */
#define VAUTO_GOOD_SHARE 10 /* a good window: at most one frame in this many late */
#define VAUTO_RESTORE_WINDOWS 6 /* good windows in a row before a step back up: 30 s */
#define VAUTO_RESTORE_MAX 96    /* the longest wait the doubling reaches: 8 minutes */
#define VAUTO_FLAP_TICKS (60u * FPS_TICKS_PER_SEC) /* a step down this soon after a step up: too soon */

/* What vauto_frame() did. */
#define VAUTO_SAME 0
#define VAUTO_LOWER 1 /* a step down */
#define VAUTO_RAISE 2 /* a step back up */

typedef struct {
    int down;         /* steps taken below the player's setting */
    int base;         /* the setting they were taken from (-1: none yet) */
    uint64_t last;    /* the previous frame's end; 0 before the first */
    uint64_t start;   /* when the window began */
    uint64_t quiet;   /* no decision before this time */
    int frames, late; /* in the window */
    int good;         /* good windows in a row since the last step */
    int need;         /* good windows a step up waits for (VAUTO_RESTORE_WINDOWS ..) */
    uint64_t raised;  /* when the last step up was; 0: none since the last step down */
} VAuto;

void vauto_init(VAuto *v);

/* The view to use when the player's setting is setting: setting less the
 * steps down, never under min_view; if setting is not the one the steps were
 * taken from, they are forgotten first. */
int vauto_view(VAuto *v, int setting, int min_view);

/* A frame ended at time now. VAUTO_LOWER if a step down was taken this
 * frame (tell the player; vauto_view() now gives one less), VAUTO_RAISE if
 * a step came back up (one more), else VAUTO_SAME. setting and min_view as
 * for vauto_view(); loading: the world is loading (meshes still being made
 * for a new place). */
int vauto_frame(VAuto *v, uint64_t now, bool loading, int setting, int min_view);

#endif
