#ifndef BREW_UI_H
#define BREW_UI_H

#include <stdbool.h>
#include <stdint.h>

#include "bag.h"
#include "box.h"
#include "chest.h"

/* PLAY-8: a brewing stand's screen, in a chest's place (chest.h, brew set),
 * as an anvil's is (anvil_ui.h): four slots of its Box, the ingredient
 * (slot 0) over three bottles (1 .. 3), moved in and out as a chest's are,
 * and a BREW button. Tapping it with an ingredient that brews something
 * (potion_brew(), potion.h) and at least one bottle of water turns every
 * bottle of water into that potion and uses one of the ingredient. No
 * fuel and no waiting. Pure C, so the PC tests run it. */

#define BREW_UI_INGREDIENT_CELL 4 /* the panel's cells (bag.h): the top row's middle */
#define BREW_UI_BOTTLE_CELL 21    /* the bottom row's middle three, from here */
#define BREW_UI_SLOTS 4
#define BREW_UI_X (BAG_X0 + 6 * HOTBAR_PITCH) /* 211: the button, the middle row's right */
#define BREW_UI_Y (BAG_Y0 + HOTBAR_PITCH + 2)
#define BREW_UI_W (3 * HOTBAR_PITCH - 4)
#define BREW_UI_BTN_H (HOTBAR_PITCH - 4)
#define BREW_UI_R 72 /* the panel: a dark plum */
#define BREW_UI_G 52
#define BREW_UI_B 78

/* The stand's slot (0 .. 3) at panel cell `cell`, or CHEST_NONE. */
int brew_ui_slot(int cell);

/* May the stand's slot s hold id: nothing; in slot 0 an ingredient that
 * brews; in 1 .. 3 a bottle of water or a potion? */
bool brew_ui_slot_ok(int s, int id);

/* Is (x, y) on the button? */
bool brew_ui_button_at(int x, int y);

/* What the box b would brew to (BLOCK_AIR: nothing). */
int brew_ui_makes(const Box *b);

/* A tap at (x, y) with a brewing stand's screen open, its own slots shown:
 * on the button, brew if it can, and true; else false (chest_touch() has it). */
bool brew_ui_touch(Chest *c, Boxes *bs, int x, int y);

/* Draw the panel while a brewing stand's screen shows (else nothing). */
void brew_ui_draw_bgr8(unsigned char *buf, int w, int h, const Chest *c, Boxes *bs, const uint32_t *atlas);

#endif
