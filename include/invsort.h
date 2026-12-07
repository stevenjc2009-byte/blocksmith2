#ifndef INVSORT_H
#define INVSORT_H

#include <stdbool.h>

#include "chest.h"

/* UI-4: sorting and quick moves, for the bag (bag.h) and a chest's screen
 * (chest.h). Pure C, so the PC tests run it.
 *
 * SORT: with the bag open, a SORT button under SAVE (in the gap between
 * the experience bar and the bag) sorts the bag's 27 slots; on a chest's
 * or a barrel's screen one between its name and MORE sorts the slots
 * shown (that half of the chest, or the bag under BAG). The hotbar is
 * never sorted: it is what is in hand. A sort puts stacks of one kind
 * together, as full as they go (item_count_max()), tools and anything
 * else that never stacks kept one to a slot, in id order, the empty
 * slots last. Nothing is lost or made.
 *
 * Quick move: with a slot held the same button reads MOVE, and tapping it
 * moves that stack across (tapping the held slot again still only lets
 * go): with the bag open, a bag slot's into the hotbar and a
 * hotbar slot's into the bag; on a chest's or barrel's screen, a chest
 * slot's into the bag, then the hotbar, and a bag or hotbar slot's into
 * the half of the chest shown. It goes onto stacks of its kind first,
 * then into the first empty slot; what does not fit stays. On a server
 * the chest's slots that changed go up as for any move (netbox.h). */

#define INVSORT_BAG_X 254 /* SAVEUI_X: under SAVE */
#define INVSORT_BAG_Y 68
#define INVSORT_BAG_W 60
#define INVSORT_BAG_H 16 /* y 68 .. 83: the bag's panel starts at 86 */
#define INVSORT_CHEST_X 86 /* past the longest name, BARREL, before MORE (154) */
#define INVSORT_CHEST_Y CHEST_CLOSE_Y
#define INVSORT_CHEST_W 64
#define INVSORT_CHEST_H CHEST_CLOSE_H

/* Sort n slots (ids, counts) as above. */
void inv_sort(int block[], int count[], int n);

/* Move the stack (*id, *n) into the n_slots slots (block, count): onto
 * stacks of its kind, then the first empty one. True if any moved; *id is
 * BLOCK_AIR (and *n 0) once all of it has. */
bool inv_move_into(int *id, int *n, int block[], int count[], int n_slots);

/* Is (x, y) on the bag's SORT, on the chest screen's SORT? */
bool invsort_bag_hit(int x, int y);
bool invsort_chest_hit(int x, int y);

/* Does chest screen c have a SORT button and quick moves (a chest's or a
 * barrel's, or the bag under BAG for SORT)? */
bool invsort_chest_sorts(const Chest *c);
bool invsort_chest_moves(const Chest *c);

/* Draw the button at (x0, y0), bw x bh, as the screen's other grey
 * buttons: MOVE if move, else SORT. */
void invsort_button_bgr8(unsigned char *buf, int w, int h, int x0, int y0, int bw, int bh, bool move);

#endif
