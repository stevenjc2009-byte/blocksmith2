#ifndef HUD_H
#define HUD_H

#include "survival.h"

/* The hearts and food on the bottom screen (roadmap row 5-04), in a
 * survival world only: ten hearts from the left edge and ten food icons
 * from the right, in one row under the BAG and SAVE tabs, over the bag's
 * panel. Each icon is a 7 by 7 picture drawn at twice the size and stands
 * for two points (survival.h): whole, half or empty. The hearts fill from
 * the left, the food from the right, as in Minecraft, so a half icon is
 * the heart's left half and the food's right half. Pure C, no 3DS calls,
 * so the PC tests run it. */

#define HUD_ICONS (SURVIVAL_MAX / 2)
#define HUD_ICON 14  /* the 7-pixel picture at twice the size */
#define HUD_PITCH 15
#define HUD_Y 46     /* clear of the tabs (y 6 .. 33) and the bag (y 86 on) */
#define HUD_HEART_X0 7                                 /* the first heart's left */
#define HUD_FOOD_X0 (320 - 7 - HUD_ICON)               /* 299: the first food icon's left */
#define HUD_EMPTY_GREY 45                              /* an empty icon */

/* The left edge of heart k (0 the leftmost) and food icon k (0 the
 * rightmost). */
int hud_heart_x(int k);
int hud_food_x(int k);

/* Draw the hearts and food of s. */
void hud_draw_bgr8(unsigned char *buf, int w, int h, const Survival *s);

#endif
