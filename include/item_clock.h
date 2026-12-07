#ifndef ITEM_CLOCK_H
#define ITEM_CLOCK_H

#include <stdbool.h>

#include "hotbar.h"

/* ITM-3: the clock. With one in the chosen hotbar slot, the bottom screen's
 * empty middle (while nothing is open, as the compass's) also shows the time
 * of day: a dial left of the compass with an hour and a minute hand, and
 * "HH:MM" under it. Sunrise (sky.h's time of day 0) is 06:00, noon (0.25)
 * 12:00, sunset (0.5) 18:00, midnight (0.75) 00:00; the whole part of the
 * saved time (the moon's day) is not read. Pure C, no 3DS calls, so the PC
 * tests run it; bottom.c draws it. */

#define CLOCK_TEXT_LEN 16
#define CLOCK_CX 56   /* the dial's middle... */
#define CLOCK_CY 138
#define CLOCK_R 40    /* ...and its ring's outer radius, as the compass's */
#define CLOCK_HOUR 22 /* the hour hand's length */
#define CLOCK_MIN 32  /* and the minute hand's */
#define CLOCK_TEXT_Y 184

/* The minute of the 24-hour day (0 .. 1439) at daytime (sky.h). */
int clock_minute(float daytime);

/* "06:30" for that daytime, into out. */
void clock_text(float daytime, char out[CLOCK_TEXT_LEN]);

/* Where the hands' tips are, as pixels from the dial's middle (x right, y
 * down), for minute of the day: hour hand, then minute hand. */
void clock_hands(int minute, int *hx, int *hy, int *mx, int *my);

/* Is a clock in the chosen hotbar slot? */
bool clock_held(const Hotbar *hb);

/* Draw the dial, its hands and the time for daytime into the bottom
 * screen's picture (BGR8, w x h as fb_put_bgr8() describes). */
void clock_draw_bgr8(unsigned char *buf, int w, int h, float daytime);

#endif
