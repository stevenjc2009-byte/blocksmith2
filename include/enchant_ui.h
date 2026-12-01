#ifndef ENCHANT_UI_H_INCLUDED
#define ENCHANT_UI_H_INCLUDED

#include <stdbool.h>
#include <stdint.h>

#include "bag.h"
#include "box.h"
#include "chest.h"
#include "survival.h"

/* sto-: an enchanting table's screen, in a chest's place (chest.h, table
 * set): one slot (its Box's slot 0) for a tool, moved in and out as a
 * chest's are, and beside it the table's three offers for that tool
 * (ench_offers(), enchant.h), each a button with its enchantment and its
 * cost in levels of experience (xp.h); the player's level is under the
 * slot. Tapping an offer the player has the levels for enchants the tool
 * and takes them. Only a tool not yet enchanted goes in. Pure C, so the
 * PC tests run it. */

/* The panel's cell (bag.h) of the tool: the middle row, second across. */
#define ENCHANT_UI_TOOL_CELL 10
#define ENCHANT_UI_X (BAG_X0 + 3 * HOTBAR_PITCH) /* 109: the offers, one a row */
#define ENCHANT_UI_W 200
#define ENCHANT_UI_H (HOTBAR_PITCH - 4)
#define ENCHANT_UI_LEVEL_X BAG_X0
#define ENCHANT_UI_LEVEL_Y (BAG_Y0 + 2 * HOTBAR_PITCH + 13)
#define ENCHANT_UI_R 60 /* the panel */
#define ENCHANT_UI_G 40
#define ENCHANT_UI_B 84
#define ENCHANT_UI_OK_R 128 /* an offer the player can take */
#define ENCHANT_UI_OK_G 72
#define ENCHANT_UI_OK_B 180
#define ENCHANT_UI_NO_R 76 /* one they have not the levels for, or none */
#define ENCHANT_UI_NO_G 64
#define ENCHANT_UI_NO_B 86

/* The table's slot (0) at panel cell `cell`, or CHEST_NONE. */
int enchant_ui_slot(int cell);

/* May the table's slot hold id: nothing, or a tool not yet enchanted? */
bool enchant_ui_slot_ok(int id);

/* The offer (0 .. ENCH_OFFERS - 1) whose button is at (x, y), or -1. */
int enchant_ui_offer_at(int x, int y);

/* A tap at (x, y) with a table's screen open, its own slots shown: on an
 * offer's button, enchant the tool with it if s has the levels (taken from
 * s), and true; else false (chest_touch() has it). */
bool enchant_ui_touch(Chest *c, Boxes *bs, Survival *s, int x, int y);

/* Draw the panel while a table's screen shows (else nothing): the slot,
 * the held slot framed in gold, the offers, and s's level. */
void enchant_ui_draw_bgr8(unsigned char *buf, int w, int h, const Chest *c, Boxes *bs,
                          const Survival *s, const uint32_t *atlas);

#endif
