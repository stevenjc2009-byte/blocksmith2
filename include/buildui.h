#ifndef BUILDUI_H
#define BUILDUI_H

#include <stdbool.h>

#include "build.h"
#include "craft.h"
#include "gamemode.h"

/* Row 9-12: the TOOLS tab and panel on the bottom screen of a creative
 * world (build.h). The tab sits where CRAFT's is in survival (right of
 * MAP) and is not there while the block picker is open (its page buttons
 * use the place). Open, the panel (the bag's place) holds a page of up to
 * eight buttons in two rows of four; page 0: MARK A, MARK B, LINE, CLEAR
 * over FILL, WALL, COPY, PASTE; page 1 (BUILD-1, BUILD-3): UNDO, SPHERE,
 * HOLLOW, CIRCLE over REPLACE, MIRROR; page 2 (BUILD-2): SAVE, LOAD and
 * SLOT n (the card slot they use). Under them the marks and the note, and at the right the MORE
 * button (BACK on the last page) that turns the page. A tap on a button leaves a
 * request in Build.req for the world's frame (build_act()). Pure C. */

#define BUILDUI_TAB_X CRAFT_TAB_X
#define BUILDUI_TAB_Y CRAFT_TAB_Y
#define BUILDUI_TAB_W CRAFT_TAB_W
#define BUILDUI_TAB_H CRAFT_TAB_H

#define BUILDUI_COLS 4
#define BUILDUI_BTN_W 72
#define BUILDUI_BTN_H 30
#define BUILDUI_GAP 6
#define BUILDUI_X0 7
#define BUILDUI_Y0 93
#define BUILDUI_PANEL_Y 86 /* the dark panel, y 86..195, x 3..316 */
#define BUILDUI_PANEL_H 110
#define BUILDUI_INFO_Y 160 /* the marks line; the note is 12 lower */
#define BUILDUI_PAGES 3
#define BUILDUI_MORE_X 250 /* BUILD-1: MORE / BACK, right of the marks line */
#define BUILDUI_MORE_Y 160
#define BUILDUI_MORE_W 63
#define BUILDUI_MORE_H 28

/* Is (x, y) on the TOOLS tab? */
bool buildui_tab_hit(int x, int y);

/* The request of the button under (x, y) on page `page`, BREQ_NONE for
 * none (where they are). */
BuildReq buildui_button_at(int page, int x, int y);

/* Is (x, y) on the MORE / BACK button? */
bool buildui_more_hit(int x, int y);

/* A tap: creative only. The tab opens or shuts the panel (not while the
 * picker is open); open, MORE / BACK turns the page and a button leaves
 * its request. True if the tap was the tools'. */
bool buildui_touch(Build *bd, GameMode mode, bool picker_open, int x, int y);

/* Draw the tab (not while picker_open) and the open panel; nothing in a
 * survival world. */
void buildui_draw_bgr8(unsigned char *buf, int w, int h, const Build *bd, GameMode mode,
                       bool picker_open);

#endif
