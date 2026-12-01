#ifndef UPDATE_DRAW_H
#define UPDATE_DRAW_H

#include "update.h"

/* Row 7-14: drawing the update screen (update.h) and the hint for it on
 * the title screen. Pure C, no 3DS calls, so the PC tests run it.
 *
 * The bottom screen (320 x 240, BGR8 as fb_put_bgr8() keeps it): the
 * settings screen's background; "GAME UPDATE" (3 times the font's size)
 * at UPD_TITLE_Y; the line (upd_line(), twice the font's size) at
 * UPD_LINE_Y, gold when an update is found or installed, red when
 * something failed, white otherwise; the detail in grey at UPD_DETAIL_Y;
 * while INSTALLING a bar UPD_BAR_W x UPD_BAR_H at (UPD_BAR_X, UPD_BAR_Y),
 * dark, filled blue from the left by upd_bar_fill(); the buttons where
 * the world list's "A  OPEN" (blue) and "X  NEW" (grey) are.
 *
 * The font has no '.' or '%': the words here are drawn by
 * upd_text_draw_bgr8(), which draws those two itself. */

#define UPD_TITLE_Y 30
#define UPD_LINE_Y 84
#define UPD_DETAIL_Y 112
#define UPD_BAR_X 20
#define UPD_BAR_Y 140
#define UPD_BAR_W 280
#define UPD_BAR_H 16
#define UPD_BAR_R 20 /* the bar's empty part */
#define UPD_BAR_G 22
#define UPD_BAR_B 30

/* The hint on the title screen's top screen (400 x 240, title.c), twice
 * the font's size, white over a dark shadow: the game's version
 * ("V0.1.0") at the bottom left and UPD_HINT at the bottom right, both
 * UPD_HINT_INSET in from the edge, their top at UPD_HINT_Y. */
#define UPD_HINT "SELECT CHECK FOR UPDATE"
#define UPD_HINT_Y 218
#define UPD_HINT_INSET 8

/* Like font_draw_bgr8() (same width as font_text_width()), but '.' and
 * '%' are drawn too. */
void upd_text_draw_bgr8(unsigned char *buf, int w, int h, int x, int y, const char *text,
                        int scale, unsigned char r, unsigned char g, unsigned char b);

/* The update screen over the whole bottom screen's picture (w x h). */
void upd_draw_bgr8(unsigned char *buf, int w, int h, const Update *u);

/* The hint over the top screen's picture already there (w x h seen). */
void upd_hint_draw_bgr8(unsigned char *buf, int w, int h);

#endif
