#ifndef SCANSCREEN_H
#define SCANSCREEN_H

#include <3ds.h>
#include <stdbool.h>
#include <stdint.h>

#include "fps.h"

/* The scan screen's loop (roadmap row 9-13, seedqr.h), opened by SCAN QR
 * on the new-world screen: the outer camera's picture fills the bottom
 * screen, with a line of words under it; a seed code in view is read (every
 * other picture) and its seed given back at once. B, or a tap, goes back
 * with nothing; a code that is not a Blocksmith seed shows "NOT A SEED
 * CODE" and goes on looking; no camera shows "NO CAMERA" for a moment and
 * goes back. The top screen goes on showing the title screen (title.h).
 * 3DS calls, so not in the PC tests.
 *
 * show_fps: draw the frame counter (SHOW FPS). */
typedef enum {
    SCAN_BACK,  /* nothing read: back to the new-world screen */
    SCAN_FOUND, /* *seed is the code's seed */
    SCAN_QUIT   /* the system is closing the game */
} ScanResult;

ScanResult scanscreen_run(FpsCounter *fps, u64 *paced, bool show_fps, uint32_t *seed);

#endif
