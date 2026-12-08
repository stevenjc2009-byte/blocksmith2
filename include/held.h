#ifndef HELD_H
#define HELD_H

#include <stdbool.h>

#include "itemmodel.h"
#include "mat4.h"
#include "mesh.h"

/* The held block (roadmap row 3-05, kickoff I-7): the chosen hotbar slot's
 * block, shown in the bottom right of the top screen, turned so its top and
 * two sides show. R and L swing it: it dips forward and down and comes back
 * over HELD_SWING_TIME seconds. An empty slot shows nothing. Plain C, no
 * 3DS calls, so the PC tests run it; hand.c draws it over everything else
 * (no depth test: it is never hidden by a wall the player stands against).
 *
 * Its place is in view space (the camera at the origin looking down -z,
 * +x right, +y up, camera.h): its middle at (HELD_X, HELD_Y, HELD_Z), turned
 * HELD_TURN radians about the vertical and tipped HELD_TILT towards the eye,
 * HELD_SIZE blocks across. */

#define HELD_X 0.72f
#define HELD_Y -0.31f
#define HELD_Z -1.3f
#define HELD_TURN 0.28f   /* about the vertical: a corner towards the eye, which sees it from the left */
#define HELD_TILT 0.35f   /* its top tipped towards the eye, so the top face shows */
#define HELD_SIZE 0.40f
#define HELD_VERTS_MAX ITEMMODEL_MAX_VERTS /* the most held_build() writes: a block's 108 at most, else an item's model */
#define HELD_SWING_TIME 0.25f /* seconds */
#define HELD_SWING_TIP 0.6f   /* radians it tips forward at the swing's deepest */
#define HELD_SWING_DIP 0.16f  /* how far it dips down and in then */
#define HELD_SWITCH_TIME 0.22f /* seconds a slot change takes: down, swap, up */
#define HELD_LOWER 0.8f        /* how far (view units) the hand drops, out of sight, in a slot change */
#define HELD_BOB_X 0.02f       /* walking: how far the held thing sways sideways ... */
#define HELD_BOB_Y 0.025f      /* ... and up and down (view units, at full walk) */
#define HELD_UNSET (-1)

typedef struct {
    float swing; /* seconds of the swing left; 0: still */
    float over;  /* seconds the last step ran past the swing's end (held_dig() takes them on) */
    int again;   /* held_dig() was called during this swing: the next begins the moment it ends */
    int shown;   /* the id drawn (HELD_UNSET before the first held_want()) */
    int want;    /* the id the hotbar has: shown follows it halfway through a slot change */
    int switching; /* a slot change is going */
    float sw;    /* how far through it, 0 .. 1 */
    float bx, by; /* the walk's sway of the hand, view units (held_bob()) */
} Held;

/* Still. */
void held_init(Held *h);

/* Start a swing, or start it again if one is going. */
void held_swing(Held *h);

/* R held on a block being dug: start the next swing if the last is over,
 * taking on the time the last step ran past its end, so the swings run on
 * with no pause at the loop point. A swing still going is left. */
void held_dig(Held *h);

/* Move the swing on by dt seconds. */
void held_step(Held *h, float dt);

/* The hotbar now holds id. A change of id lowers the hand out of sight,
 * swaps what is shown at the bottom, and raises it again (a new id
 * mid-change is taken at the bottom). The first call shows id at once. */
void held_want(Held *h, int id);

/* The id to draw (after held_want()). */
int held_shown(const Held *h);

/* How far the hand is lowered by a slot change: 0 none, 1 right down. */
float held_lower(const Held *h);

/* The walk's sway: phase (radians) and amp (0 .. 1) as FigureWalk has them.
 * amp 0 leaves the hand where it is. */
void held_bob(Held *h, float phase, float amp);

/* How deep in the swing it is: 0 still, rising to 1 halfway through and
 * back to 0 at the end. */
float held_dip(const Held *h);

/* How far through the swing it is, 0 .. 1: 0 still, 1 at its very end
 * (heldpose.h turns it into a hand's arc, which is back at rest at both). */
float held_phase(const Held *h);

/* The held block's vertices: block `block` (BLOCK_*) as mesh_block() makes
 * it, moved so the middle of its cell is at the origin, with torch light at
 * least t on every vertex (a torch keeps its own glow) and t's sky light
 * (overnight 11-30: light.h packs both in t). Returns the number
 * of vertices written: 0 for air or a value that is no block. */
int held_build(int block, float t, MeshVertex *out);

/* Row 9-05: is `block` drawn as a flat item model (itemmodel.h)? True for
 * every item with a tile; blocks are cubes. held_build() then writes its
 * cached model (up to HELD_VERTS_MAX vertices), tinted if a dye, with t on
 * every vertex; out needs room for HELD_VERTS_MAX. */
bool held_flat(int block);

/* Where held_build()'s vertices of a block go in view space, swing and
 * all. Put a projection in front of it to draw. A flat item is placed by
 * heldpose.h. */
void held_place(Mat4 *out, const Held *h);

#endif
