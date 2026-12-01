#ifndef MAPTOUCH_H
#define MAPTOUCH_H

#include <stdbool.h>

#include "break.h"
#include "camera.h"
#include "dropped.h"
#include "gamemode.h"
#include "hotbar.h"
#include "maptab.h"
#include "player.h"
#include "survival.h"
#include "world.h"

/* Touch the map to build (roadmap row 9-11). With the map open, the BUILD
 * button in its bottom left corner turns touches from nothing into edits:
 * a tap on a map cell puts the held block on top of the highest solid block
 * of that column, and with BREAK (a second button, shown while building)
 * takes the column's top block away. Dragging edits each cell the stylus
 * enters once (a quick drag is walked cell by cell, so no gap is left).
 * The map is drawn at one zoom only, 2 pixels to a column (maptab.h), so a
 * touch maps to a column by maptouch_cell().
 *
 * Reach: the distance from the player's eye to the middle of the block hit
 * (the column's top solid block, or the block broken) must be at most the
 * normal reach, RAY_REACH, in survival, and MAPTOUCH_CREATIVE_REACH in a
 * creative world. A cell in reach is lit white, one out of it red, and a
 * circle shows the reach across the ground. Everything else is the normal
 * L and R path's: place_hit() and break_cell() (shapes, doors, beds, rails,
 * water, the player's body, the world's floor), use_placed() using one up
 * in survival, use_mined() for the drops and the tool's wear. Survival
 * breaks are at once (no mining time) but never take water or lava.
 * Pure C, no 3DS calls, so the PC tests can run it; survive_map.c (3DS)
 * does the bits, sounds and rebuilds. */

#define MAPTOUCH_CREATIVE_REACH 32.0f

enum { MAPTOUCH_NOTHING, MAPTOUCH_PLACED, MAPTOUCH_BROKE };

typedef struct {
    World *w;
    Player *p;
    const Camera *cam; /* the way the player faces (yaw), for what turns */
    Hotbar *hb;
    const GameRules *r;
    Survival *s;
    Dropped *d;
} MapTouchCtx;

typedef struct {
    int kind;        /* MAPTOUCH_* */
    int x, y, z;     /* where a block went in, or came out */
    HandBroke broke; /* for MAPTOUCH_BROKE, what break_cell() filled in */
} MapTouchResult;

/* The blocks the map's edits reach under rules r. */
float maptouch_reach(const GameRules *r);

/* The world column under touch point (px, py): false if it is outside the
 * map's drawing area. */
bool maptouch_cell(const MapTab *m, int px, int py, int *wx, int *wz);

/* Is the middle of block (x, y, z) within reach blocks of the player's eye? */
bool maptouch_in_reach(float reach, const Player *p, int x, int y, int z);

/* Column (x, z)'s highest solid block (block_solid()), or -1 if there is
 * none (or its chunk is not loaded); and its top block that a break can
 * take: the highest that is not air or water, or -1. */
int maptouch_place_y(const World *w, int x, int z);
int maptouch_break_y(const World *w, int x, int z);

/* The touch screen this frame while the map is open (the map shut, nothing
 * happens): down, held and the stylus at (px, py) as bottom_input()'s.
 * Handles the BUILD and BREAK buttons and queues edits (m->qx, m->qz).
 * True if the touch was the map's own, so nothing under it is tapped. */
bool maptouch_input(MapTab *m, bool down, bool held, int px, int py);

/* The map is shut: building off, nothing queued. */
void maptouch_shut(MapTab *m);

/* Make one queued edit, column (x, z): place the held block, or with
 * `breaking` take the top block. See above for the rules; nothing happens
 * (kind MAPTOUCH_NOTHING) out of reach, with nothing placeable held, or
 * when the normal path would refuse. */
MapTouchResult maptouch_apply(const MapTouchCtx *c, bool breaking, int x, int z);

/* Draw the BUILD button, and while building the BREAK button, the cell
 * under the stylus and the reach circle, over the map (maptab_draw.c). */
void maptouch_draw_bgr8(unsigned char *buf, int w, int h, const MapTab *m);

#endif
