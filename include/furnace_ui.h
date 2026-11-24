#ifndef FURNACE_UI_H
#define FURNACE_UI_H

#include <stdint.h>

#include "bag.h"
#include "box.h"
#include "hotbar.h"

/* A furnace's screen (roadmap row 5-09): the chest's (chest.h), with
 * FURNACE over it and, in the chest's 27 slots' place, a grey panel
 * holding the furnace's three (furnace.h) where three of those slots are
 * (bag_slot_at()'s numbering): what is cooked at the top, the fuel under
 * it, and between them a flame that burns down as the fire does; an arrow
 * from the flame's row fills as the cooking goes, towards what came out.
 * The panel's other places hold nothing. Pure C, so the PC tests run it. */

#define FURNACE_UI_IN_CELL 2    /* the top row, third across */
#define FURNACE_UI_FUEL_CELL 20 /* the bottom row, third across */
#define FURNACE_UI_OUT_CELL 15  /* the middle row, seventh across */
#define FURNACE_UI_R 118        /* the panel */
#define FURNACE_UI_G 118
#define FURNACE_UI_B 122

/* The flame: in the middle row's third place, between the input and the
 * fuel, lit from its bottom up. */
#define FURNACE_UI_FLAME_W 12
#define FURNACE_UI_FLAME_H 24
#define FURNACE_UI_FLAME_X (BAG_X0 + 2 * HOTBAR_PITCH + (HOTBAR_PITCH - FURNACE_UI_FLAME_W) / 2)
#define FURNACE_UI_FLAME_Y (BAG_Y0 + HOTBAR_PITCH + (HOTBAR_PITCH - FURNACE_UI_FLAME_H) / 2)
#define FURNACE_UI_FLAME_R 240
#define FURNACE_UI_FLAME_G 140
#define FURNACE_UI_FLAME_B 30

/* The arrow: across the middle row's places 4 to 6, filled from the left. */
#define FURNACE_UI_ARROW_X (BAG_X0 + 3 * HOTBAR_PITCH + 4)
#define FURNACE_UI_ARROW_W (3 * HOTBAR_PITCH - 8)
#define FURNACE_UI_ARROW_H 10
#define FURNACE_UI_ARROW_Y (BAG_Y0 + HOTBAR_PITCH + (HOTBAR_PITCH - FURNACE_UI_ARROW_H) / 2)

#define FURNACE_UI_DARK_R 40 /* the flame's and the arrow's unlit part */
#define FURNACE_UI_DARK_G 40
#define FURNACE_UI_DARK_B 44

/* The furnace slot (FURNACE_IN ..) at the panel's place cell, or -1 (the
 * same as CHEST_NONE) for a place holding nothing. */
int furnace_ui_slot(int cell);

/* The panel's place (as above) of furnace slot s. */
int furnace_ui_cell(int s);

/* How many of the flame's rows are lit: as many of FURNACE_UI_FLAME_H as
 * its fire has left of its burning, at least one while it burns at all. */
int furnace_ui_flame(const Box *b);

/* How many of the arrow's columns are filled: as many of
 * FURNACE_UI_ARROW_W as the cooking has gone of FURNACE_COOK_MS. */
int furnace_ui_arrow(const Box *b);

/* Draw the panel (w by h, as bag_draw_bgr8()): its grey, b's three slots,
 * the flame and the arrow. */
void furnace_ui_draw_bgr8(unsigned char *buf, int w, int h, const Box *b, const uint32_t *atlas);

#endif
