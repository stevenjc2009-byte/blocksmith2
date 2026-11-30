#ifndef PICKER_H
#define PICKER_H

#include <stdbool.h>
#include <stdint.h>

#include "bag.h"
#include "craft.h"
#include "hotbar.h"

/* The creative block picker (roadmap row 5-03, kickoff I-3): in a creative
 * world the bag's tab reads BLOCKS and opens this instead of the bag. Open,
 * it shows every block a player can hold, in the bag's three rows of nine
 * slots, a page at a time; tapping one puts it in the chosen hotbar slot,
 * in place of what was there, and the picker stays open. Hotbar taps still
 * choose a slot while it is open, so filling the hotbar is: tap a slot, tap
 * a block. A gold frame marks the block in the chosen slot. Page buttons
 * 1, 2, ... sit left of the tab while it is open. Nothing is used up: the
 * picker never runs out. Water is not in it (it cannot be held).
 * Pure C, no 3DS calls, so the PC tests can run it.
 *
 * Bottom-screen points are as the touch screen reports them: x 0..319 from
 * the left, y 0..239 from the top. */

#define PICKER_PER_PAGE BAG_SLOTS /* 27, laid out like the bag's slots */
#define PICKER_PAGE_W 28          /* a page button: square, the tab's height */
#define PICKER_PAGE_GAP 4
#define PICKER_PAGE_X0 CRAFT_TAB_X /* creative has no CRAFT tab: its place (row 7-04) */
#define PICKER_PAGE_Y BAG_TAB_Y

typedef struct {
    bool open;
    int page; /* 0 .. picker_pages() - 1 */
} Picker;

/* Shut, on the first page. */
void picker_init(Picker *pk);

/* How many blocks it holds, and on how many pages. */
int picker_count(void);
int picker_pages(void);

/* Its i-th block (0 .. picker_count() - 1), in block.h's order; BLOCK_AIR
 * for any other i. */
int picker_block(int i);

/* The page button under (x, y): 0 .. picker_pages() - 1, or -1 if none
 * (where they are, open or not). */
int picker_page_at(int x, int y);

/* A tap at (x, y): the tab opens or shuts it; while open, a page button
 * turns to that page and a slot with a block puts it in hb's chosen slot.
 * True if the tap was the picker's; false leaves it for the hotbar. */
bool picker_touch(Picker *pk, Hotbar *hb, int x, int y);

/* Draw the tab, and while open the panel, the page's blocks, the gold frame
 * round hb's chosen block if it is on this page, and the page buttons (the
 * open one lighter), into the bottom screen's picture like bag_draw_bgr8().
 * atlas is blocktex_build()'s. Nothing else is touched. */
void picker_draw_bgr8(unsigned char *buf, int w, int h, const Picker *pk, const Hotbar *hb,
                      const uint32_t *atlas);

#endif
