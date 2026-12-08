#ifndef INFOPANEL_H
#define INFOPANEL_H

/* FEAT-5: the bottom screen's info panel. With nothing open over the
 * bottom screen's middle and the map shut (as the compass, which already
 * shows X, Y and Z), two lines at its bottom right, under the facing
 * letters and right of the dial: the part of the day ("NIGHT") and the
 * moon's phase ("FULL MOON"). Words, not a time: a held clock (ITM-3)
 * still tells the minute. White at scale 1, right-aligned to INFOPANEL_X1.
 * Pure C, no 3DS calls, so the PC tests run it; bottom.c draws it. */

#define INFOPANEL_X1 314 /* the lines end here */
#define INFOPANEL_Y 168  /* the first line's top; the dial ends at x 200 */
#define INFOPANEL_PITCH 12
#define INFOPANEL_W 96   /* the box both lines stay in: x INFOPANEL_X1 - INFOPANEL_W .. INFOPANEL_X1 */
#define INFOPANEL_HT 20  /* y INFOPANEL_Y .. + INFOPANEL_HT, above the hotbar (y 200) */

enum { INFO_NIGHT, INFO_DAWN, INFO_MORNING, INFO_NOON, INFO_AFTERNOON, INFO_DUSK, INFO_PERIODS };

/* The part of the day at daytime (sky.h; item_clock.h's 24-hour clock):
 * NIGHT before 05:00 and from 19:00, DAWN to 07:00, MORNING to 11:00, NOON
 * to 13:00, AFTERNOON to 17:00, DUSK to 19:00. */
int infopanel_period(float daytime);
const char *infopanel_period_name(int period);

/* The moon's phase (sky_moon_phase()) as words: 0 "FULL MOON" ... 4 "NEW MOON". */
const char *infopanel_moon_name(int phase);

/* Both lines for daytime (its whole part is the moon's day), into the
 * bottom screen's picture (BGR8, w x h as fb_put_bgr8() describes). */
void infopanel_draw_bgr8(unsigned char *buf, int w, int h, float daytime);

#endif
