#ifndef VIEW_H
#define VIEW_H

#include <stdbool.h>

#include "mat4.h"
#include "settings.h"
#include "survive.h"
#include "weather.h"

/* Row 7-08: the top screen's picture each frame, moved out of main.c
 * (400-line rule) when the camera got its three views (camview.h). The
 * world is drawn from the view's camera: the sky, the chunks, the bits,
 * the animals, drops and signs, then the player figure (figure.h) in the
 * two views from outside, then the water; the held block in the bottom
 * right only in first person, the crosshair in first person and behind.
 * Breaking and placing still use the eye (sp->cam). 3DS only. */

/* The camera view button (keymap.h): the next view. Call it only while
 * playing, alive and with the settings shut. */
void view_switch(Settings *s);

/* Draw the frame. sneak: sneaking (the figure leans); dt: seconds since
 * the last frame (the figure's walk). view_ring: the view distance in use (the
 * setting, less what IMP-1 took off; the sky's fog follows it). In photo mode (row 7-11) from its
 * camera, with no hand, held block or crosshair, and a photo taken of it
 * if one was asked for (photo_play.h). */
void view_draw(const SurviveParts *sp, const Mat4 *proj, float daytime, const Weather *weather,
               Settings *s, int view_ring, bool sneak, float dt);

/* Free the sky's and the figure's vertex memory. */
void view_exit(void);

#endif
