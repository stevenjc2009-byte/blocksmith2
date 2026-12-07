#ifndef ANVIL_UI_H
#define ANVIL_UI_H

#include <stdbool.h>
#include <stdint.h>

#include "bag.h"
#include "box.h"
#include "chest.h"
#include "survival.h"

/* PLAY-9: an anvil's screen, in a chest's place (chest.h, anvil set), as
 * an enchanting table's is (enchant_ui.h): two slots (its Box's 0 and 1),
 * the tool on the left and what mends or joins it on the right, moved in
 * and out as a chest's are; beside them one button with what they make
 * (anvil_deal(), anvil.h) and its cost in levels, and the player's level
 * under the slots. Tapping the button with the levels to spare puts what
 * is made in the left slot, takes what it used from the right, and takes
 * the levels. Pure C, so the PC tests run it. */

#define ANVIL_UI_LEFT_CELL 9   /* the panel's cells (bag.h): the middle row, first across */
#define ANVIL_UI_RIGHT_CELL 11 /* and third */
#define ANVIL_UI_X (BAG_X0 + 3 * HOTBAR_PITCH) /* 109: the button */
#define ANVIL_UI_Y (BAG_Y0 + HOTBAR_PITCH + 2)
#define ANVIL_UI_W 200
#define ANVIL_UI_BTN_H (HOTBAR_PITCH - 4)
#define ANVIL_UI_R 70 /* the panel: iron grey */
#define ANVIL_UI_G 72
#define ANVIL_UI_B 78

/* The anvil's slot (0 or 1) at panel cell `cell`, or CHEST_NONE. */
int anvil_ui_slot(int cell);

/* May the anvil's slot s hold id: nothing; on the left a tool that wears,
 * on the right anything? */
bool anvil_ui_slot_ok(int s, int id);

/* Is (x, y) on the button? */
bool anvil_ui_button_at(int x, int y);

/* A tap at (x, y) with an anvil's screen open, its own slots shown: on the
 * button, make what the slots make if s has the levels (taken from s), and
 * true; else false (chest_touch() has it). */
bool anvil_ui_touch(Chest *c, Boxes *bs, Survival *s, int x, int y);

/* Draw the panel while an anvil's screen shows (else nothing). */
void anvil_ui_draw_bgr8(unsigned char *buf, int w, int h, const Chest *c, Boxes *bs, const Survival *s,
                        const uint32_t *atlas);

#endif
