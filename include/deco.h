#ifndef DECO_H
#define DECO_H

#include <stdbool.h>

#include "dropped.h"
#include "hotbar.h"
#include "mesh.h"
#include "shape.h"
#include "world.h"

/* BUILD-4: banners and item frames, shaped blocks (shape.h, SHAPE_DECO)
 * hung on the side of the block behind them. Pure C, no 3DS calls.
 *
 * A banner is a cloth on a bar, white when made. L on it with a dye held
 * dyes it that dye's colour (one dye used in a survival world); its colour
 * is its cell's state (DECO_DYE), so it is saved with the chunk and goes
 * to a server as any edit does. Broken, it drops a white banner.
 *
 * An item frame keeps one thing in a Box (box.h), as a chest keeps its
 * things, drawn on its board facing out (deco_mesh_build(), drawn with the
 * signs' words). L on an empty one with something held puts one of it in
 * (a tool whole); L on a full one takes its thing out, dropped before it
 * in a survival world. Broken, it drops its thing too (use.c). Only in a
 * world of one's own: on a server the frames stay empty. */

#define DECO_DYE_SHIFT 2
#define DECO_DYE (15 << DECO_DYE_SHIFT) /* state bits of a banner: its dye, 0 (white) .. 15, wool's order */
#define DECO_LIFT (1.0f / 64.0f)        /* how far out from its board a frame's thing is drawn */
#define DECO_REACH 16                   /* frames this far away and nearer have their things drawn */
#define DECO_FRAMES 16                  /* ... no more than this many of them */
#define DECO_MESH_VERTS (DECO_FRAMES * MESH_FACE_VERTS)

/* Is block a banner or an item frame? */
bool deco_is(int block);

/* The state one takes put against face (FACE_*) of a block: hung on that
 * block, facing out of it; put on a top or a bottom, k (shape.h's
 * SHAPE_TURN, toward the player) is its front, hung on the cell's back. */
int deco_place_state(int face, int k);

/* Its boxes (for drawing; the body walks through it): a banner's cloth and
 * bar, a frame's board, against the side behind its front. */
int deco_boxes(int block, int state, ShapeBox out[2]);

/* A banner in state s's dye, 0 .. 15 (ITEM_DYE_WHITE + it is the dye). */
int deco_dye_of(int state);

/* What block in state s is drawn tinted by: a banner its dye's colour,
 * anything else 1, 1, 1. */
void deco_tint(int block, int state, float rgb[3]);

/* L on the banner or frame at (x, y, z) with hb's chosen thing held, in a
 * survival world if survival (things used up, a frame's thing dropped into
 * d). True if it did anything. */
bool deco_use(World *w, Hotbar *hb, bool survival, Dropped *d, int x, int y, int z);

/* The thing the frame at (x, y, z) keeps; BLOCK_AIR for none. */
int deco_frame_item(World *w, int x, int y, int z);

/* The picture a thing is drawn with in a frame: an item's icon, a block's
 * side. */
int deco_icon_tile(int id);

/* The things of the nearest DECO_FRAMES frames within DECO_REACH of
 * (px, py, pz), one square each on its board facing out, into out
 * (DECO_MESH_VERTS at most). Returns how many vertices. */
int deco_mesh_build(World *w, float px, float py, float pz, MeshVertex *out);

#endif
