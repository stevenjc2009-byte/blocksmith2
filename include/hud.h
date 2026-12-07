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

/* PLAY-1: the armor row, drawn by hud_armor_draw_bgr8() while some armor is worn: up to HUD_ARMOR_ICONS
 * shields (one for each defence point), 5 by 5 pictures at twice the size, over the hearts' left end
 * (HUD_ARMOR_Y .. +10, between the tabs and the hearts) as in Minecraft; nothing at all with 0 points. */
#define HUD_ARMOR_Y 35
#define HUD_ARMOR_PITCH 12
#define HUD_ARMOR_ICONS 10
int hud_armor_x(int k);
void hud_armor_draw_bgr8(unsigned char *buf, int w, int h, int points);

/* PLAY-4: the bubbles, drawn by hud_draw_bgr8() while the air is not full:
 * a row of up to HUD_BUBBLES, 5 by 5 pictures at twice the size, right
 * above the food (HUD_BUBBLE_Y .. +10, between the tabs and the hearts),
 * one for each second of air left (rounded up), the first at the right end
 * as in Minecraft. */
#define HUD_BUBBLES 10
#define HUD_BUBBLE 10
#define HUD_BUBBLE_Y 35
int hud_bubble_x(int k); /* the left edge of bubble k (0 the rightmost) */

/* Draw the hearts and food of s (and its bubbles). */
void hud_draw_bgr8(unsigned char *buf, int w, int h, const Survival *s);

/* sto-: the experience under them (xp.h): a green bar filling toward the
 * next level from the left, y HUD_XP_Y .. +HUD_XP_H, and the level's
 * number at the right end. Drawn only while no chest is open (its label and
 * buttons sit there; the enchanting table shows the level itself) and the
 * map is shut (its panel starts at y 64 and would cut the number in half). */
#define HUD_XP_Y 62
#define HUD_XP_H 3
#define HUD_XP_TEXT_Y 60 /* the number, scale 1: y 60 .. 66, clear of the compass's line at 68 */
void hud_xp_draw_bgr8(unsigned char *buf, int w, int h, const Survival *s);

#endif
