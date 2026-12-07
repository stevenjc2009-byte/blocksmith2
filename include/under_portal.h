#ifndef UNDER_PORTAL_H
#define UNDER_PORTAL_H

#include <stdbool.h>

#include "world.h"

/* und- group (row 9-21): the rift, the way between the world and the
 * underworld (under.h). Its frame is obsidian round a doorway two blocks
 * wide and three high, standing along x or along z: 14 blocks, corners
 * and all. Lava poured from a bucket into the doorway of a whole frame
 * lights it: the six doorway cells turn to BLOCK_RIFT. Standing in the
 * rift UNDER_PORTAL_TIME seconds takes the player across (under_link.h).
 * Pure C, no 3DS calls, so the PC tests run it. */

#define UNDER_GATE_W 2 /* the doorway, across */
#define UNDER_GATE_H 3 /* and up */
#define UNDER_PORTAL_TIME 3.0f

/* A doorway: its bottom cell nearest -x (axis 0) or -z (axis 1). */
typedef struct {
    int at[3];
    int axis; /* 0: it runs along x; 1: along z */
} UnderGate;

/* DIM-2: the frame's keystone, its top corner past the doorway's far end
 * (u UNDER_GATE_W, v UNDER_GATE_H), may be another dimension's key block
 * (dim.h) instead of obsidian: the frame is still whole, and its rift
 * leads there from home. */
#define UNDER_KEY_U UNDER_GATE_W
#define UNDER_KEY_V UNDER_GATE_H

/* Doorway cell (u across, v up) of g. */
void under_gate_cell(const UnderGate *g, int u, int v, int out[3]);

/* The whole frame round the doorway that holds block (x, y, z), every
 * doorway cell air, lava or rift: true with it in g. Along x is tried
 * first. */
bool under_gate_find(const World *w, int x, int y, int z, UnderGate *g);

/* Every doorway cell of g set to block (BLOCK_RIFT lights it, BLOCK_AIR
 * puts it out). */
void under_gate_fill(World *w, const UnderGate *g, int block);

/* Lava just poured at (x, y, z): if it is in the doorway of a whole frame,
 * the doorway is lit (every cell BLOCK_RIFT). True if it was. */
bool under_portal_light(World *w, int x, int y, int z);

/* Build a lit gate at g: the frame, the rift, and either side of the
 * frame's width a step of obsidian at the doorway's foot with air over it
 * the doorway's height (so the player can step out). */
void under_gate_build(World *w, const UnderGate *g);

/* DIM-2: as under_gate_build(), the keystone dimension dim's key block
 * (obsidian for the underworld, or for one with none). */
void under_gate_build_key(World *w, const UnderGate *g, int dim);

/* DIM-2: the dimension g's whole frame is tuned to by its keystone (the
 * underworld for a plain one). */
int under_gate_key(const World *w, const UnderGate *g);

/* The player's time in a rift: armed is false after arriving (the player
 * stands in the far rift) until they step out of it. */
typedef struct {
    float t;
    bool armed;
} UnderTimer;

void under_timer_init(UnderTimer *t);

/* dt seconds more, in_rift as now: true once in_rift UNDER_PORTAL_TIME
 * seconds while armed (then disarmed till the player steps out). */
bool under_timer_step(UnderTimer *t, bool in_rift, float dt);

/* Is the player (feet at x, y, z; 1.8 high) in a rift (feet or head)? */
bool under_in_rift(const World *w, float x, float y, float z);

#endif
