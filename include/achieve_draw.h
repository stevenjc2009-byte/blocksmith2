#ifndef ACHIEVE_DRAW_H
#define ACHIEVE_DRAW_H

#include "achieve.h"

/* The achievements' page and banner (roadmap row 7-07, achieve.h). Pure C,
 * no 3DS calls, so the PC tests run it. Both draw into a BGR8 picture
 * kept the way fb_put_bgr8() describes.
 *
 * The page is the settings screen's STATS page turned over (settings.h:
 * R, or a tap on its title, goes between the two). Its title, twice the
 * font's size, says "ACHIEVEMENTS 7 OF 18"; under it a row for each goal,
 * the font's own size: a mark at MARK_X, the name at NAME_X and what earns
 * it at HOW_X. Earned ones are bright (a gold mark, a gold name, white
 * words), the rest dim. In a world that earns none (creative) a line
 * under them says so. With no world (a NULL Achieve) it says NO WORLD
 * OPEN. The hint at the foot says what R does: "R MORE  B BACK" on the first of its
 * two pages, "R STATS  B BACK" on the second (MECH-26: ACHIEVE_PER_PAGE goals a page).
 *
 * The banner goes on the top screen while a goal's banner shows
 * (achieve.h): a box at the top middle, "ACHIEVEMENT" in gold over the
 * goal's name in white, both twice the font's size. */

#define ACHIEVE_PAGE_Y0 28 /* row i's top is Y0 + i * H; its words 1 lower */
#define ACHIEVE_PAGE_H 10
#define ACHIEVE_PER_PAGE 13 /* PLAY-10: 13, so two pages hold 25 */
#define ACHIEVE_MARK_X 6   /* a MARK x MARK square */
#define ACHIEVE_MARK 5
#define ACHIEVE_NAME_X 14
#define ACHIEVE_HOW_X 130
#define ACHIEVE_NOTE_Y 208 /* "CREATIVE WORLDS EARN NONE" */
#define ACHIEVE_DIM 96     /* the grey of what is not earned */

#define ACHIEVE_BANNER_Y 6   /* the box's top on the top screen */
#define ACHIEVE_BANNER_PAD 10 /* box edge to its words, every side */
#define ACHIEVE_BANNER_GAP 4  /* between its two lines */

/* The page over the whole w x h picture (320 x 240), after the settings
 * screen's background is filled; a NULL: no world. `more`: the second page. */
void achieve_page_draw_bgr8(unsigned char *buf, int w, int h, const Achieve *a, bool more);

/* The banner, if one shows, into the top screen's w x h picture (400 x
 * 240); nothing else is touched. */
void achieve_banner_draw_bgr8(unsigned char *buf, int w, int h, const Achieve *a);

#endif
