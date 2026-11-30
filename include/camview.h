#ifndef CAMVIEW_H
#define CAMVIEW_H

#include <stdbool.h>

#include "camera.h"
#include "save.h"
#include "world.h"

/* Row 7-08: where the top screen looks from. First person is the eye
 * itself, as before. Behind looks the same way from CAMVIEW_BACK blocks
 * back along the look line, so the crosshair still marks the block the
 * eye looks at; in front looks back at the player from as far in front,
 * with no crosshair (it would point the wrong way). The camera view button
 * (keymap.h, D-pad Up out of the box) goes round the three, and
 * settings.dat keeps the one chosen.
 *
 * A block in the way pulls the camera in: CAMVIEW_RAYS rays, one from
 * each corner of a box CAMVIEW_GAP each side of the eye, go out along the
 * line, and the camera stops at the nearest block that stops the player
 * (player_solid(): an unloaded chunk counts), so it never sees through a
 * wall. Breaking and placing still go from the eye (hand.h). Pure C, no
 * 3DS calls, so the PC tests run it. */

enum {
    CAMVIEW_FIRST,
    CAMVIEW_BEHIND,
    CAMVIEW_FRONT,
    CAMVIEW_MODES = SAVE_CAMERA_MODES
};

#define CAMVIEW_BACK 4.0f  /* blocks from the eye, with nothing in the way */
#define CAMVIEW_GAP 0.2f   /* the rays' box: wider than the near plane's corners */
#define CAMVIEW_RAYS 8
#define CAMVIEW_HIDE 0.6f  /* pulled in nearer than this: the figure is not drawn */

/* The view after mode: first person, behind, in front, first person ... */
int camview_next(int mode);

/* Is mode one of the two from outside the body (the figure drawn, the
 * held block in the first person view not)? */
bool camview_third(int mode);

/* Is the crosshair shown in mode (first person and behind)? */
bool camview_crosshair(int mode);

/* How far the camera can go from (x, y, z) along unit d, up to want
 * blocks, before a CAMVIEW_GAP box round it touches a block that stops the
 * player. */
float camview_reach(const World *w, float x, float y, float z, const float d[3], float want);

/* The camera to draw from in mode: *out is eye itself in first person;
 * otherwise moved back (behind) or forward (in front, turned round) up to
 * CAMVIEW_BACK, pulled in by blocks. Returns how far it went. */
float camview_place(const World *w, const Camera *eye, int mode, Camera *out);

/* Is the figure drawn: a view from outside, the camera at least
 * CAMVIEW_HIDE away (nearer, it would be inside the head)? */
bool camview_figure(int mode, float dist);

#endif
