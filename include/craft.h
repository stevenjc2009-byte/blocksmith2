#ifndef CRAFT_H
#define CRAFT_H

#include <stdbool.h>
#include <stdint.h>

#include "bag.h"
#include "hotbar.h"
#include "recipe.h"
#include "saveui.h"

/* The crafting grid on the bottom screen (roadmap row 5-06, kickoff P-3),
 * a survival world's only. Pure C, no 3DS calls, so the PC tests run it.
 *
 * CRAFT, left of BAG, opens a 3 by 3 grid of slots above the hotbar (the
 * bag shuts; only one is open at a time), an arrow, and the slot showing
 * what the grid makes (recipe.h). Press on a hotbar slot and drag to a
 * grid slot to put one of its stack there (an empty slot, or one of the
 * same kind); a tool (tool.h, row 6-07's upgrades) goes whole, with its
 * wear, into an empty slot only, and is used up whole when made from.
 * A press let go on the same hotbar slot chooses it. A tap on
 * a grid slot takes its stack back. A tap on what it makes makes it, if
 * the hotbar and bag have room for all of it, using one from each grid
 * slot that holds something. CRAFT again shuts it, giving the grid's
 * items back; any that do not fit stay in the grid until there is room.
 * The grid is not saved: world.dat keeps its items as if given back
 * (craft_fold()).
 *
 * Row 5-09: opened with CRAFT, only the grid's top-left 2 by 2 slots take
 * items, and only recipes that fit in 2 by 2 are made or listed. L on a
 * placed crafting table opens the whole 3 by 3 (craft_open_table()); it
 * shuts when the table goes or the player walks more than
 * CRAFT_TABLE_REACH blocks away (craft_table_gone()). */

#define CRAFT_TAB_W 64
#define CRAFT_TAB_H SAVEUI_HEIGHT
#define CRAFT_TAB_X (BAG_TAB_X - 6 - CRAFT_TAB_W) /* 86: clear of the frame counter */
#define CRAFT_TAB_Y SAVEUI_Y
#define CRAFT_X0 75     /* the grid's top-left slot */
#define CRAFT_Y0 BAG_Y0 /* 90: where the bag's slots start */
#define CRAFT_OUT_X (CRAFT_X0 + (CRAFT_SIDE + 1) * HOTBAR_PITCH) /* 211: past the arrow */
#define CRAFT_OUT_Y (CRAFT_Y0 + HOTBAR_PITCH)                    /* 124: beside the middle row */
#define CRAFT_PAD BAG_PAD /* the dark panel round it all */
#define CRAFT_NONE (-1)
#define CRAFT_TABLE_REACH 8.0f /* blocks from the player's middle to the table's */

typedef struct {
    int cell[CRAFT_CELLS];  /* row by row from the top-left; BLOCK_AIR empty */
    int count[CRAFT_CELLS]; /* 0 for an empty slot, else 1 .. STACK_MAX */
    bool open;
    bool list;          /* the recipe list showing, not the grid (craft_list.h) */
    int page;           /* the list's page (row 5-10), 0 up */
    int drag;           /* the hotbar slot a press began on, or CRAFT_NONE */
    int drag_x, drag_y; /* where the finger was last */
    bool table;         /* opened from a crafting table (row 5-09): the whole 3 by 3 */
    int table_x, table_y, table_z; /* that table */
} Craft;

/* Shut, the grid empty and showing, nothing dragged. */
void craft_init(Craft *c);

/* How many slots across the grid works with: CRAFT_SIDE (3) opened from a
 * crafting table, else 2 (row 5-09). */
int craft_side(const Craft *c);

/* Does grid slot i take items now: one of the top-left craft_side() by
 * craft_side(), or one still holding something (left there when its items
 * did not fit back, so it can be emptied)? */
bool craft_cell_used(const Craft *c, int i);

/* L on the crafting table at (x, y, z) in a survival world: the bag shuts
 * and the grid opens whole (3 by 3), for that table. */
void craft_open_table(Craft *c, Bag *bag, int x, int y, int z);

/* With the grid open from a table: is that table gone, the block at its
 * place now block_there, or is it more than CRAFT_TABLE_REACH from the
 * player's middle (feet at (px, py, pz), one block up)? Then the grid
 * should shut (craft_close()). False whenever the grid is not open from a
 * table. */
bool craft_table_gone(const Craft *c, float px, float py, float pz, int block_there);

/* Is (x, y) on CRAFT? */
bool craft_tab_hit(int x, int y);

/* The grid slot under (x, y), 0 .. CRAFT_CELLS - 1, or -1 for none. */
int craft_cell_at(int x, int y);

/* Is (x, y) on the slot showing what the grid makes? */
bool craft_out_hit(int x, int y);

/* What the grid makes now, or 0 (NULL) for nothing (or for a recipe
 * wider or taller than craft_side()). */
const Recipe *craft_recipe(const Craft *c);

/* A press at (x, y): CRAFT opens or shuts the grid (craft_close()); with
 * it open, LIST gives the grid's items back and shows the recipe list
 * (craft_list.h, which then takes the presses), a hotbar slot starts a
 * drag, a grid slot gives its stack back, the made slot makes
 * (craft_make()). True if the press was the grid's (every press while it
 * is open), false to pass it on. */
bool craft_press(Craft *c, Hotbar *hb, Bag *bag, int x, int y);

/* The finger, still down, now at (x, y). */
void craft_move(Craft *c, int x, int y);

/* The finger let go, where craft_move() last saw it: over a grid slot,
 * one of the dragged hotbar slot's stack goes there if it can (a tool
 * whole, into an empty one: row 6-07); over the
 * hotbar slot it began on, that slot is chosen. The drag ends. */
void craft_release(Craft *c, Hotbar *hb);

/* Make what the grid makes, n of it given (item_give_n()), one taken from
 * each grid slot that holds something (all of a tool). Nothing if the grid makes nothing
 * or the hotbar and bag have no room for all n. True if it was made. */
bool craft_make(Craft *c, Hotbar *hb, Bag *bag);

/* Shut the grid, giving its items back as far as they fit; the rest stays
 * in the grid. A table's grid becomes CRAFT's 2 by 2 again. */
void craft_close(Craft *c, Hotbar *hb, Bag *bag);

/* Give the grid's items into hb and bag (copies of the real ones, for
 * world.dat) as craft_close() would, leaving c as it is. */
void craft_fold(const Craft *c, Hotbar *hb, Bag *bag);

/* Draw CRAFT, and while open the LIST / GRID button and either the
 * recipe list (craft_list_draw_bgr8(), from what hb and bag hold) or the
 * grid, its counts, the arrow, what it makes and how many, and the
 * dragged slot's block under the finger with a gold frame on the slot it
 * came from. hb gives the dragged block. */
void craft_draw_bgr8(unsigned char *buf, int w, int h, const Craft *c, const Hotbar *hb,
                     const Bag *bag, const uint32_t *atlas);

#endif
