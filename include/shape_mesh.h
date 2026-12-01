#ifndef SHAPE_MESH_H
#define SHAPE_MESH_H

#include "block.h"
#include "chunk_mesh.h"
#include "shape.h"

/* shp-: the shaped blocks' triangles (shape.h): each of its boxes
 * (shape_parts()) as up to six faces, its base's tile laid across them as
 * across a whole block (so a slab shows the bottom half of the planks),
 * shaded per side as a door is (mesh.h), with one light t (torch and sky)
 * for the whole cell and no corner shadows. */

/* The most vertices one shaped cell writes. */
#define SHAPE_MESH_VERTS (SHAPE_BOXES_MAX * MESH_BLOCK_VERTS)

/* The shaped block at local (x, y, z) of chunk c (nb its neighbours, as
 * chunk_mesh.h's): its state from the chunk, a fence's or pane's links
 * from the blocks beside it. A box face lying on a side of the cell is
 * left out when bit 1 << FACE_* of hide is set (an opaque block there).
 * Writes to out at world (ox + x, y, oz + z), light t, or with out
 * NULL only counts. Returns the vertices (MESH_FACE_VERTS a face). */
int shape_mesh_cell(const Chunk *c, const Chunk *const nb[NB_COUNT], int x, int y, int z, int hide,
                    MeshVertex *out, float ox, float oz, float t);

/* fxs-: the height a torch or lantern at local (x, y, z) of chunk c is
 * drawn from: y, less what the top of the block under it is short of
 * full height (shape_rest_top(): on a bottom slab, y - 0.5). */
float shape_mesh_rest_y(const Chunk *c, int x, int y, int z);

/* The hide bits of the cell at p: bit 1 << FACE_* set when the cell at
 * p + step[FACE_*] is opaque (chunk_mesh.c's cell table). */
int shape_mesh_hide(const uint8_t *p, const int step[FACE_COUNT], int opaque);

/* A held or dropped one (mesh_block()): shape_item()'s boxes with the
 * cell's low corner at (x, y, z), every face. Returns the vertices, at most
 * MESH_ITEM_VERTS; 0 for a block that is not shaped. */
int shape_mesh_item(MeshVertex *out, float x, float y, float z, int block);

#endif
