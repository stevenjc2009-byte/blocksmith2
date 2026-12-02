#ifndef HELDPOSE_H
#define HELDPOSE_H

#include "figure.h"
#include "held.h"
#include "mat4.h"

/* How the first-person hand holds what it carries (the hold-: group).
 * Plain C, no 3DS calls, so the PC tests run it; hand.c draws with it.
 *
 * Every thing held has a kind (heldpose_kind()). A tool (pickaxe, axe,
 * shovel, hoe, sword, fishing rod) is gripped by its handle end, which sits
 * in the fist at the lower right of the top screen, the head up and forward
 * and leaning in towards the middle; it shows as the thick sprite model
 * (itemmodel.h) from a slanted angle. Any other flat item (food, a dye...)
 * is held smaller and flatter. A block keeps its block hold (held.h).
 *
 * Its place is in view space (the camera at the origin looking down -z,
 * +x right, +y up): heldpose_place() gives the matrix for the vertices
 * held_build() writes, for the kind at its rest, with the swing's dip. */

enum {
    HOLD_BLOCK,   /* a cube (held_place()); also anything held_flat() is not */
    HOLD_ITEM,    /* a flat item that is not a tool */
    HOLD_PICKAXE,
    HOLD_AXE,
    HOLD_SHOVEL,
    HOLD_HOE,
    HOLD_SWORD,
    HOLD_ROD,
    HOLD_KINDS
};

/* The kind of thing id (a block id, an item id, or air) is held as. */
int heldpose_kind(int id);

/* Is kind one held by a handle (HOLD_PICKAXE on up)? */
int heldpose_is_tool(int kind);

/* Where the handle's gripped point is, in view space, at rest. */
void heldpose_hand(int kind, float out[3]);

/* The matrix that puts a model of `kind` (held_build()'s vertices) in view
 * space, h's swing and all. */
void heldpose_place(Mat4 *out, int kind, const Held *h);

/* The held thing (held_build()'s n vertices for id) on a figure's right
 * hand, for the third person view and for other players: a tool gripped by
 * its handle (figure_held_tool), another flat item small and centred
 * (figure_held_item), a block as a block (figure_held). Returns the
 * number of vertices written to out. */
int heldpose_on_figure(MeshVertex *out, const MeshVertex *model, int n, int id, const FigurePose *pose);

#endif
