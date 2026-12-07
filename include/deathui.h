#ifndef DEATHUI_H
#define DEATHUI_H

#include <stdbool.h>

#include "gamemode.h"

/* The bottom screen while the player is dead (roadmap row 5-04), in the
 * place of the hotbar, the bag and SAVE. Under the NORMAL and KEEP ITEMS
 * death rules it says YOU DIED, whether the items are lost or kept, and
 * has a RESPAWN button. Under ONE CHANCE it says GAME OVER: the world is
 * over, and there is no button; START saves and quits as always, and the
 * world opens on this screen again. Pure C, no 3DS calls, so the PC tests
 * run it. */

#define DEATHUI_R 96 /* the screen: a dark red */
#define DEATHUI_G 22
#define DEATHUI_B 26
#define DEATHUI_TITLE_Y 48
#define DEATHUI_NOTE_Y 90
#define DEATHUI_BUTTON_W 140
#define DEATHUI_BUTTON_H 36
#define DEATHUI_COORDS_Y 110 /* MECH-10: where they died, between the note and the button */
#define DEATHUI_BUTTON_X ((320 - DEATHUI_BUTTON_W) / 2) /* 90 */
#define DEATHUI_BUTTON_Y 130

/* Does a tap at (x, y) press RESPAWN? Never under ONE CHANCE. */
bool deathui_hit(DeathRule d, int x, int y);

/* Draw the whole screen for death rule d. */
void deathui_draw_bgr8(unsigned char *buf, int w, int h, DeathRule d);

/* MECH-10: write the block they died in, "X 12  Y 63  Z -40", over the screen
 * deathui_draw_bgr8() drew. */
void deathui_coords_bgr8(unsigned char *buf, int w, int h, int x, int y, int z);

#endif
