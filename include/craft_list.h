#ifndef CRAFT_LIST_H
#define CRAFT_LIST_H

#include <stdbool.h>
#include <stdint.h>

#include "bag.h"
#include "craft.h"
#include "hotbar.h"
#include "recipe.h"

/* The recipe list (roadmap row 5-07, kickoff P-3): "tap what you want from
 * the recipes you can make". Pure C, no 3DS calls, so the PC tests run it.
 *
 * With CRAFT open, the LIST button left of the grid swaps the grid for a
 * list of what the hotbar and bag hold enough for, in recipe.c's order,
 * each slot showing what it makes and how many (the button then reads
 * GRID, to swap back). Going to the list gives the grid's items back, as
 * shutting CRAFT does. A tap on a list slot makes it at once: one of each
 * ingredient is taken, from the bag's slots first and then the hotbar's
 * (so the block in hand goes last), and what it makes is given
 * (item_give_n()); nothing happens unless there is room for all of it
 * once the ingredients are gone. A hotbar tap chooses that slot. CRAFT
 * remembers which of the two was showing. A page of the list is
 * CRAFT_LIST_MAX slots in rows of five over the grid's place. Row 5-10's
 * bed made sixteen recipes, so a list longer than a page shows a MORE
 * button under the LIST / GRID one, which turns to the next page; on the
 * last it reads BACK and turns to the first. A test fails once recipe.c
 * holds more recipes than CRAFT_LIST_PAGES pages, so the list grows
 * before any recipe could go missing from it. */

#define CRAFT_LIST_COLS 5
#define CRAFT_LIST_ROWS CRAFT_SIDE
#define CRAFT_LIST_MAX (CRAFT_LIST_COLS * CRAFT_LIST_ROWS) /* 15: one page */
#define CRAFT_LIST_PAGES 13 /* BUILD-6: hopper, dropper, note block went past 180; the v0.4.0 blocks: some 35 more; mel-: the pumpkin seeds made recipe 121; row 6-07's upgrades: 39 recipes; shp-: 51 with the shaped blocks'; blk-: 31 more, room for others' */
#define CRAFT_LIST_ALL (CRAFT_LIST_MAX * CRAFT_LIST_PAGES)
#define CRAFT_MODE_X HOTBAR_X0 /* 7: the LIST / GRID button, left of the grid */
#define CRAFT_MODE_Y CRAFT_Y0  /* 90 */
#define CRAFT_MODE_W 60
#define CRAFT_MODE_H SAVEUI_HEIGHT
#define CRAFT_PAGE_X CRAFT_MODE_X /* the MORE / BACK button, under it */
#define CRAFT_PAGE_Y (CRAFT_MODE_Y + CRAFT_MODE_H + 6) /* 124 */

/* Do the hotbar and bag hold all r needs (one of each shape cell that is
 * not BLOCK_AIR; RECIPE_ANY_LOG takes any log)? */
bool craft_can_make(const Recipe *r, const Hotbar *hb, const Bag *bag);

/* The recipes craft_can_make() says yes to that fit in side by side slots
 * (row 5-09: craft_side(), 2 without a crafting table), in recipe_at()
 * order, into out[0 .. max - 1]. Returns how many there are (more than max
 * if some did not fit). */
int craft_list(const Hotbar *hb, const Bag *bag, int side, const Recipe *out[], int max);

/* Make r once from the hotbar and bag, as above. True if it was made;
 * false leaves both as they were. */
bool craft_list_make(const Recipe *r, Hotbar *hb, Bag *bag);

/* Is (x, y) on the LIST / GRID button? */
bool craft_mode_hit(int x, int y);

/* Is (x, y) on the MORE / BACK button (CRAFT_MODE_W by CRAFT_MODE_H at
 * CRAFT_PAGE_X, CRAFT_PAGE_Y; there only while the list runs past a
 * page)? */
bool craft_page_hit(int x, int y);

/* The page showing of a list n long: c->page while that page holds some
 * of it, else the first (0). */
int craft_list_page(const Craft *c, int n);

/* The list slot under (x, y), 0 .. CRAFT_LIST_MAX - 1 on the page
 * showing, or -1 for none. */
int craft_list_at(int x, int y);

/* A press at (x, y) while the list shows (CRAFT open, c->list): the
 * button swaps to the grid, MORE / BACK turns the page, a list slot makes
 * its recipe, a hotbar slot is chosen. Anything else does nothing. */
void craft_list_press(Craft *c, Hotbar *hb, Bag *bag, int x, int y);

/* Draw the button (both views, CRAFT open) and, with c->list, the list:
 * the dark panel, a slot for each recipe it can make (what it makes, how
 * many), empty slots after them, or NOTHING / TO MAKE when there is none. */
void craft_list_draw_bgr8(unsigned char *buf, int w, int h, const Craft *c, const Hotbar *hb,
                          const Bag *bag, const uint32_t *atlas);

#endif
