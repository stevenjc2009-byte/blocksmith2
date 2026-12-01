#ifndef PICKER_H
#define PICKER_H

#include <stdbool.h>
#include <stdint.h>

#include "bag.h"
#include "craft.h"
#include "font.h"
#include "hotbar.h"

/* The creative block picker (roadmap row 5-03, kickoff I-3): in a creative
 * world the bag's tab reads BLOCKS and opens this instead of the bag. Open,
 * it shows every block a player can hold, in the bag's three rows of nine
 * slots, a page at a time; tapping one puts it in the chosen hotbar slot,
 * in place of what was there, and the picker stays open. Hotbar taps still
 * choose a slot while it is open, so filling the hotbar is: tap a slot, tap
 * a block. A gold frame marks the block in the chosen slot. Two arrow
 * buttons sit left of the tab while it is open, back a page and on a page
 * (round from the last page to the first and back), and PAGE N OF M over
 * the panel says where it is: any number of pages fits (blk-, 11-30). Nothing is used up: the
 * picker never runs out. Water is not in it (it cannot be held).
 * Pure C, no 3DS calls, so the PC tests can run it.
 *
 * Bottom-screen points are as the touch screen reports them: x 0..319 from
 * the left, y 0..239 from the top. */

#define PICKER_PER_PAGE BAG_SLOTS /* 27, laid out like the bag's slots */
#define PICKER_PAGE_BUTTONS 2     /* back a page, on a page */
#define PICKER_PAGE_W 28          /* an arrow button: square, the tab's height */
#define PICKER_PAGE_GAP 4
#define PICKER_PAGE_X0 CRAFT_TAB_X /* creative has no CRAFT tab: its place (row 7-04) */
#define PICKER_PAGE_Y BAG_TAB_Y
#define PICKER_LABEL_SCALE 2
#define PICKER_ARROW 8 /* an arrow's columns: 2 pixels tall at its point, 16 at its back */
#define PICKER_LABEL_PAD 3 /* the dark strip round PAGE N OF M, this much wider each side */
#define PICKER_LABEL_Y (BAG_Y0 - BAG_PAD - 4 - FONT_H * PICKER_LABEL_SCALE - PICKER_LABEL_PAD) /* 65 */

typedef struct {
    bool open;
    int page; /* 0 .. picker_pages() - 1 */
} Picker;

/* Shut, on the first page. */
void picker_init(Picker *pk);

/* How many blocks it holds, and on how many pages. */
int picker_count(void);
int picker_pages(void);

/* Row 9-06: how many of picker_count() are items: every item (item.h) but
 * the enchanted ones (enchant.h), tools, swords, food, dyes, buckets and
 * the rest, after the blocks. */
int picker_item_count(void);

/* Its i-th block or item (0 .. picker_count() - 1): the blocks in block.h's
 * order, then the items in item.h's (row 9-06; the three buckets were the
 * only ones before); BLOCK_AIR for any other i. */
int picker_block(int i);

/* What count a slot gets when id is picked: a tool its full uses
 * (tool_uses(): that is what its count means), anything else one. */
int picker_stack(int id);

/* The arrow button under (x, y): 0 back a page, 1 on a page, or -1 if
 * none (where they are, open or not). */
int picker_page_at(int x, int y);

/* The words over the panel for page (0-based): "PAGE 3 OF 4". out holds
 * at least 24 chars. */
void picker_label(int page, char *out);

/* A tap at (x, y): the tab opens or shuts it; while open, a page button
 * turns a page (wrapping round) and a slot with a block puts it in hb's chosen slot.
 * True if the tap was the picker's; false leaves it for the hotbar. */
bool picker_touch(Picker *pk, Hotbar *hb, int x, int y);

/* Draw the tab, and while open the panel, the page's blocks, the gold frame
 * round hb's chosen block if it is on this page, the two arrow buttons and
 * the PAGE N OF M strip, into the bottom screen's picture like bag_draw_bgr8().
 * atlas is blocktex_build()'s. Nothing else is touched. */
void picker_draw_bgr8(unsigned char *buf, int w, int h, const Picker *pk, const Hotbar *hb,
                      const uint32_t *atlas);

#endif
