#ifndef TITLE_VIEW_H
#define TITLE_VIEW_H

#include <stdint.h>

#include "camera.h"

/* Row 7-01: the title screen's view. Behind the start screens (start.h)
 * the top screen shows a world of its own, made from TITLE_SEED round its
 * spawn, the camera standing high over the spawn and turning slowly, with
 * the game's name over it (title.h draws it). Pure C, no 3DS calls, so the
 * PC tests run it. */

#ifndef TITLE_SEED
#define TITLE_SEED 7u /* the title world's seed (-DTITLE_SEED=... to try others) */
#endif
#define TITLE_TIME 0.22f    /* its time of day (sky.h): late morning, the sun high */
#define TITLE_VIEW 3        /* its view distance: 7 x 7 chunks */
#define TITLE_TURN 0.07f    /* radians a second it turns: once round in 90 s */
#define TITLE_EYE 10.0f     /* the eye this high over the spawn's top block */
#define TITLE_PITCH (-0.17f) /* looking about 10 degrees down */

#define TITLE_NAME "BLOCKSMITH 2"
#define TITLE_NAME_SCALE 5 /* each font pixel 5 x 5 screen pixels */
#define TITLE_NAME_Y 36    /* its top edge, pixels down the top screen */
#define TITLE_SHADOW 2     /* its dark copy behind, this far right and down */

/* The camera `seconds` after the title screen opened, over world column
 * (x, z) whose top block is at y `ground`: over the column's middle,
 * TITLE_EYE above that block's top, facing north at first and turning
 * right by TITLE_TURN a second, yaw kept within 0..2pi. */
void title_view(int x, int z, int ground, float seconds, Camera *out);

/* Where the name's left edge goes to stand in the middle of a screen
 * `screen_w` pixels wide. */
int title_name_x(int screen_w);

#endif
