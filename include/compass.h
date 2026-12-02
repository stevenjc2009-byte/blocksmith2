#ifndef COMPASS_H
#define COMPASS_H

#include "maptab.h"

/* Coordinates and compass (roadmap row 7-05), on the bottom screen's empty
 * middle while no panel is open (the map, bag, picker, crafting grid, chest
 * and furnace each use that space). Three things: the block the player's
 * feet are in as "X 12  Y 64  Z -30", the way they face as one of N NE E SE
 * S SW W NW, and a dial whose needle always points to north as seen from
 * where they face: its red end is north, so facing north it points up and
 * facing east (+X) it points left. North is -Z, east +X, south +Z, west -X,
 * as on the map tab. Redrawn each frame with the rest of the bottom screen.
 * Yaw is camera.h's: 0 faces north, more turns right. Pure C, no 3DS calls,
 * so the PC tests can run it. */

#define COMPASS_TEXT_LEN 48
#define COMPASS_COORD_Y 68 /* the coordinate line (scale 2), centred across the screen */
#define COMPASS_CX 160     /* the dial's middle... */
#define COMPASS_CY 138
#define COMPASS_R 40       /* ...and its ring's outer radius: y 98 .. 178 */
#define COMPASS_NEEDLE 32  /* north end's length */
#define COMPASS_TAIL 20    /* the south end's (OPT-7: bottom_dirty.c reads it too) */
#define COMPASS_FACE_X 212 /* the facing letters (scale 3), beside the dial */
#define COMPASS_FACE_Y 128

/* The whole number a coordinate is in: its floor, so -0.5 is -1. */
int compass_floor(float v);

/* "X 12  Y 64  Z -30" for a player at (x, y, z), into out. */
void compass_text(float x, float y, float z, char out[COMPASS_TEXT_LEN]);

/* Which of the 8 ways yaw faces: 0 N, 1 NE, 2 E, 3 SE, 4 S, 5 SW, 6 W, 7 NW.
 * Each takes the 45 degrees centred on it; a yaw of any size or sign wraps. */
int compass_facing(float yaw);

/* That way's name: "N" ... "NW". */
const char *compass_facing_name(int facing);

/* Where the needle's north end is, as screen pixels from the dial's middle
 * (x right, y down), len long, when facing yaw. */
void compass_needle(float yaw, int len, int *dx, int *dy);

/* Draw the coordinates, facing and dial for the player m holds (maptab.h's
 * x, y, z, yaw) into the bottom screen's picture (BGR8, w x h as
 * fb_put_bgr8() describes). */
void compass_draw_bgr8(unsigned char *buf, int w, int h, const MapTab *m);

#endif
