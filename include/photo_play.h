#ifndef PHOTO_PLAY_H
#define PHOTO_PLAY_H

#include <3ds.h>
#include <stdbool.h>

#include "photo.h"
#include "settings.h"
#include "survive.h"

/* Row 7-11: photo mode in the game (photo.h). 3DS calls (the buttons and
 * the top screen's picture), so not in the PC tests; the rules are in
 * photo.c, settings.c and photo_file.c, which are. */

/* Each frame, before the settings screen's keys: starts photo mode if it
 * was asked for (its camera where the camera view has it now) and ends it
 * on EXIT or death (settings_photo_step()). While it is up the Circle Pad
 * flies its camera, the look keys turn it, the camera view's and sneak's
 * buttons raise and lower it, the break button asks for a photo and the
 * place button freezes the time of day, as do its boxes on the bottom
 * screen; the player stands still (falling as ever) and keys held when it
 * starts are added to *stale, so they do nothing till let go. True while
 * it is up: the game's own keys and taps are then left alone. */
bool photo_step(const SurviveParts *sp, Settings *s, u32 *stale, float dt);

/* After gpu_frame_end(), photo mode up: if a photo was asked for, the top
 * screen's picture saved as the next free photo_NNNN.png in PHOTO_DIR and
 * what came of it shown ("SAVED 0007", photo_file.h). */
void photo_capture(Photo *p);

#endif
