#ifndef MAPTAB_H
#define MAPTAB_H

#include <stdbool.h>

#include "bag.h"
#include "mapstore.h"
#include "saveui.h"
#include "world.h"

/* The MAP tab and the live map (roadmap row 7-04), on the bottom screen in
 * both game modes. The tab sits between the frame counter and CRAFT; tapping
 * it opens the map, tapping it again shuts it. Open, the map fills the
 * space above the hotbar and below the hearts and food: the land round the
 * player seen from above, 2 by 2 screen pixels to a block column, 152 by 64
 * columns, the player's column in the middle. World -Z (north) is at the top
 * and +X (east) to the right. The colour of a column is its top block's
 * (mapcolor.h), a shade lighter where it is higher than the column on its
 * -Z side and a shade darker where lower; columns never seen are near-black.
 * The player is a small white arrow in the middle, pointing the way they
 * face. The hotbar goes on working with the map open. What was seen is
 * kept in the store (mapstore.h, saved as map.dat, save_map.h); the map
 * redraws from it each frame it is open, so it changes as the player moves
 * and as blocks change. Pure C, no 3DS calls, so the PC tests can run it.
 *
 * The bag, the crafting grid, the creative picker and a chest's screen
 * never show together with the map: opening one shuts the others
 * (bottom.c). */

#include "remoteplayer.h" /* FEAT-10 */

#define MAP_TAB_X 52
#define MAP_TAB_W 44
#define MAP_TAB_Y SAVEUI_Y
#define MAP_TAB_H SAVEUI_HEIGHT

#define MAP_PANEL_X 7 /* the dark frame: x 7..312, y 64..195 */
#define MAP_PANEL_Y 64
#define MAP_PANEL_W 306
#define MAP_PANEL_H 132
#define MAP_VIEW_X 8 /* the drawing area inside it, 304 by 128 */
#define MAP_VIEW_Y 66
#define MAP_PX 2     /* screen pixels to a block column, each way */
#define MAP_COLS 152 /* block columns across and down the drawing area */
#define MAP_ROWS 64
#define MAP_ARROW_X (MAP_VIEW_X + MAP_COLS) /* the arrow's middle pixel: 160, 130 */
#define MAP_ARROW_Y (MAP_VIEW_Y + MAP_ROWS)
#define MAP_N_X (MAP_PANEL_X + MAP_PANEL_W / 2 - 5) /* the "N" mark (row 7-05), scale 2: x 155, y 68 */
#define MAP_N_Y (MAP_VIEW_Y + 2)

/* Row 9-11, touch the map to build (maptouch.h): BUILD and BREAK buttons in
 * the map's bottom left corner, over the columns too far for any reach. */
#define MAP_BUILD_X (MAP_VIEW_X + 2)
#define MAP_BUILD_W 40
#define MAP_BREAK_X (MAP_BUILD_X + MAP_BUILD_W + 4)
#define MAP_BREAK_W 40
#define MAP_BTN_H 14
#define MAP_BTN_Y (MAP_VIEW_Y + MAP_ROWS * MAP_PX - MAP_BTN_H - 2)
#define MAP_EDIT_MAX 160 /* edits queued between two frames: a full drag across */
/* UI-1: the MARK button, bottom right: waypoint mode (waypoint.h). */
#define MAP_WP_W 40
#define MAP_WP_X (MAP_VIEW_X + MAP_COLS * MAP_PX - MAP_WP_W - 2)

typedef struct {
    bool open;
    float x, z, yaw; /* where the player is and faces (maptab_follow()) */
    float y;         /* their feet's height (maptab_height()), for the coordinates (row 7-05) */
    MapStore store;  /* where they have been */
    bool build;      /* row 9-11: touches edit the world instead of nothing */
    bool brk;        /* ...and take blocks away rather than put them down */
    float reach;     /* blocks the edits reach, for the circle (maptouch_reach()) */
    bool touching;   /* a stylus is down in build mode, last at cell (last_x, last_z) */
    int last_x, last_z;
    bool hover;      /* the cell (hover_x, hover_z) is under the stylus */
    int hover_x, hover_z;
    int qn;          /* edits waiting for the game to make them: qx[i], qz[i] */
    int qx[MAP_EDIT_MAX], qz[MAP_EDIT_MAX];
    bool mark;       /* MECH-10: a death marker at column (mark_x, mark_z) (maptab_mark()) */
    int mark_x, mark_z;
    bool wp;         /* UI-1: waypoint mode: a tap asks about a waypoint, */
    bool wp_ask;     /* ...which the game is still to ask: at column (wp_x, wp_z) */
    int wp_x, wp_z;
    const RemotePlayers *others; /* FEAT-10: other players, dots on the map; NULL: none */
} MapTab;

/* Shut, nothing seen. */
void maptab_init(MapTab *m);

/* maptab_init(), and give world w the store to keep (world_set_map()):
 * call it before any chunk loads. */
void maptab_start(MapTab *m, World *w);

/* Is (x, y) on the tab? */
bool maptab_hit(int x, int y);

/* The player stands at world (x, z) facing yaw (camera.h: 0 is north,
 * more turns right). Call it each frame before drawing. */
void maptab_follow(MapTab *m, float x, float z, float yaw);

/* The player's feet are at height y (row 7-05, compass.h). */
void maptab_height(MapTab *m, float y);

/* MECH-10: mark column (x, z) with a red X, or none (on false). In view it is
 * at the column, its middle white (MAP_MARK_RGB); off the view it sticks to
 * the nearest edge in orange (MAP_MARK_FAR_RGB) so it points the way. */
#define MAP_MARK_RGB 0xFF2828
#define MAP_MARK_FAR_RGB 0xFF9020
/* FEAT-10: the other players on a server (others, remoteplayer.h), each a
 * dot in their own colour (maptab_other_rgb()) MAP_OTHER_DOT pixels square
 * in a black frame one pixel wide, on their column; drawn over the
 * waypoints, under the arrow. One off the view is not drawn. */
#define MAP_OTHER_DOT 4
int maptab_other_rgb(int id);
void maptab_mark(MapTab *m, bool on, int x, int z);

/* The colour of world column (x, z) as the map shows it, into rgb[3]: its
 * top block's colour with the relief shade, or near-black if never seen. */
void maptab_column_rgb(const MapStore *ms, int x, int z, int rgb[3]);

/* Is the arrow's pixel at offset (u, v) from its middle (each -2..2) white
 * when the player faces yaw? */
bool maptab_arrow_pixel(int u, int v, float yaw);

/* Draw the tab (lighter while open) and, open, the map, into the bottom
 * screen's picture: BGR8, w x h seen (320 x 240), kept the way
 * fb_put_bgr8() describes. */
void maptab_draw_bgr8(unsigned char *buf, int w, int h, const MapTab *m);

#endif
