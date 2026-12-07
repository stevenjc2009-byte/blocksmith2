#ifndef BAG_H
#define BAG_H

#include <stdbool.h>
#include <stdint.h>

#include "hotbar.h"
#include "saveui.h"

/* The bag (roadmap row 5-02, kickoff SC-1): 27 more block slots, opened by
 * the BAG tab on the bottom screen. Open, it shows three rows of nine slots
 * just above the hotbar, drawn like the hotbar's. Moving blocks takes two
 * taps: the first holds a slot (a gold frame round it), the second swaps
 * the two slots' blocks, the bag's or the hotbar's, either way round, and
 * lets go. Tapping the held slot again, or anywhere that is not a slot or
 * a button, just lets go. UI-4 (invsort.h): SORT sorts the bag's slots;
 * with a slot held it reads MOVE and moves that stack across. While the
 * bag is open, hotbar taps move blocks
 * and do not choose; the game goes on (walking, R and L) all the while.
 * The bag is saved with the world. Each slot holds a stack of one kind of
 * block or item (row 5-05, hotbar.h): the second tap swaps two stacks, or,
 * when both hold the same kind, moves as many of the held stack onto the
 * other as fit there (STACK_MAX), the rest staying where it was.
 * Pure C, no 3DS calls, so the PC tests can run it.
 *
 * Bottom-screen points are as the touch screen reports them: x 0..319 from
 * the left, y 0..239 from the top. */

#define BAG_SLOTS 27
#define BAG_COLS HOTBAR_SLOTS /* 9 */
#define BAG_ROWS (BAG_SLOTS / BAG_COLS)
#define BAG_X0 HOTBAR_X0                                 /* 7: over the hotbar */
#define BAG_Y0 (HOTBAR_Y0 - 8 - BAG_ROWS * HOTBAR_PITCH) /* 90 */
#define BAG_PAD 4 /* the dark panel round the slots, this much wider each side */

/* The tab: the SAVE button's size and grey, just left of it, "BAG" in white
 * in its middle; lighter while the bag is open. */
#define BAG_TAB_W 76 /* row 7-04: SAVE got narrower, BAG and BLOCKS did not */
#define BAG_TAB_H SAVEUI_HEIGHT
#define BAG_TAB_X (SAVEUI_X - 6 - BAG_TAB_W) /* 172 */
#define BAG_TAB_Y SAVEUI_Y
#define BAG_OPEN_R 110
#define BAG_OPEN_G 124
#define BAG_OPEN_B 160

/* A slot number, as bag_touch() holds it: 0 .. BAG_SLOTS - 1 the bag's
 * slots, row by row from the top-left, BAG_SLOTS + k the hotbar's slot k;
 * BAG_NONE for none. */
#define BAG_NONE (-1)

typedef struct {
    int block[BAG_SLOTS]; /* BLOCK_AIR: an empty slot */
    int count[BAG_SLOTS]; /* how many (row 5-05, hotbar.h) */
    bool open;
    int held; /* the slot the first tap held, or BAG_NONE */
} Bag;

/* Empty, shut, nothing held. */
void bag_init(Bag *b);

/* The bag a saved world kept: shut, nothing held, water taken out (it
 * cannot be held), one in each slot (playsave.c then sets the counts). */
void bag_load(Bag *b, const uint16_t blocks[BAG_SLOTS]);

/* The bag's slot under (x, y), 0 .. BAG_SLOTS - 1, or -1 if none. Where
 * the slots are, open or not. */
int bag_slot_at(int x, int y);

/* Is (x, y) on the tab? */
bool bag_tab_hit(int x, int y);

/* A tap at (x, y). The tab opens or shuts the bag (letting go of a held
 * slot). With the bag open, a tap anywhere else is the bag's, as above.
 * True if the tap was the bag's; false (the bag shut and the tab missed)
 * leaves it for the hotbar. */
bool bag_touch(Bag *b, Hotbar *hb, int x, int y);

/* The second tap: the stack in slot (p, pn) onto slot (q, qn), as ids
 * and counts. The same kind moves as many as fit; anything else swaps
 * (row 5-05), tools too (row 5-08: they never stack). The chest's screen
 * moves its stacks the same way (row 5-09, chest.h). */
void bag_move_stack(int *p, int *pn, int *q, int *qn);

/* Draw the tab, and while open the panel, the bag's slots (their counts,
 * hotbar_count_draw_bgr8()) and the gold
 * frame round the held slot (a hotbar slot's too, so draw after the
 * hotbar), into the bottom screen's picture: BGR8, w x h seen (320 x 240),
 * kept the way fb_put_bgr8() describes. atlas is blocktex_build()'s.
 * Nothing else is touched. */
void bag_draw_bgr8(unsigned char *buf, int w, int h, const Bag *b, const uint32_t *atlas);

/* Drawing helpers the picker shares (picker.h, row 5-03): a filled
 * rectangle rw x rh from (x0, y0), and the 2-pixel gold frame round the
 * slot at (x0, y0), lying just over the slot's own frame. */
void bag_rect_bgr8(unsigned char *buf, int w, int h, int x0, int y0, int rw, int rh, int r,
                   int g, int bl);
void bag_gold_bgr8(unsigned char *buf, int w, int h, int x0, int y0);

#endif
