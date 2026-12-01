#ifndef UPDATE_SCREEN_H
#define UPDATE_SCREEN_H

#include <3ds.h>
#include <stdbool.h>

#include "fps.h"

/* Row 7-14: the update screen's loop (update.h), opened by SELECT on the
 * start screens (start.c) while no backup, restore or delete is running.
 * It checks at once, then waits for the player: B goes back to the start
 * screen; A on "UPDATE ... FOUND" installs; START quits the game (not
 * mid-install). After an install only START is left: the game running is
 * the old one, so it is not played on. The top screen goes on showing the
 * title screen (title.h). 3DS calls, so not in the PC tests.
 *
 * show_fps: draw the frame counter (SHOW FPS). True if the game should
 * quit (START, an install done, or the system closing the game). */
bool update_screen_run(FpsCounter *fps, u64 *paced, bool show_fps);

#endif
