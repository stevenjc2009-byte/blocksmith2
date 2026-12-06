#ifndef MESH_H
#define MESH_H

#include <stdbool.h>

/* Building triangles for blocks. A block at (x, y, z) fills the unit box
 * from (x, y, z) to (x + 1, y + 1, z + 1). Every face is two triangles
 * (six vertices), counter-clockwise when seen from outside the block. */

typedef struct {
    float x, y, z; /* position */
    float u, v;    /* texture coordinates in the block texture picture */
    float r, g, b; /* brightness, the same in all three: faces are shaded by
                      the way they face, so a block's edges show, and each
                      corner is darkened by the blocks round it (row 3-01).
                      The top of grass is also multiplied by its biome's tint
                      (row 4-02), so those three differ */
    float t;       /* torch light, 0 (none) to 1 (a torch's own cell), row
                      3-03 (light.h); the shader lights the vertex by the
                      brighter of the daylight and this, tinted warm */
} MeshVertex;

#define MESH_FACE_VERTS 6
#define MESH_BLOCK_VERTS (6 * MESH_FACE_VERTS)
/* shp-: the most mesh_block() writes: three boxes, for a held or dropped
 * fence or gate (shape_mesh.h). */
#define MESH_ITEM_VERTS (3 * MESH_BLOCK_VERTS)

/* A torch (row 3-03) is a thin stick, not a cube: MESH_TORCH_HALF either
 * side of its cell's middle across x and z, from the cell's floor up to
 * MESH_TORCH_HEIGHT. Five faces, no bottom (it stands on a block). */
#define MESH_TORCH_HALF (1.0f / 16.0f)
#define MESH_TORCH_HEIGHT (10.0f / 16.0f)
#define MESH_TORCH_FACES 5
#define MESH_TORCH_VERTS (MESH_TORCH_FACES * MESH_FACE_VERTS)

/* Soft corner shadows (roadmap row 3-01, ambient occlusion): each corner of
 * a face gets a level from 0 (darkest) to MESH_AO_OPEN (nothing round it),
 * from the three cells that touch that corner in the layer just outside the
 * face (chunk_mesh.h says which). */
#define MESH_AO_OPEN 3

/* Brightness of a face: top 1.0, east and west 0.8, north and south 0.6,
 * bottom 0.5. */
float mesh_face_shade(int face);

/* How much a corner at shadow level `level` keeps of its face's brightness:
 * 0.6 at level 0 up to 1.0 at MESH_AO_OPEN, in even steps (a slight
 * darkening); 1.0 for a level out of range. */
float mesh_ao_scale(int level);

/* Corner `corner` (0 to 3) of face `face` (FACE_* from block.h): its offset
 * (each 0 or 1) from the block's low corner. The corners go bottom-left,
 * bottom-right, top-right, top-left as seen from outside the block; for side
 * faces "up" is +y, the top face is seen from above with -z up, the bottom
 * face from below with +z up. */
const signed char *mesh_face_corner(int face, int corner);

/* Write the six vertices of one face (FACE_* from block.h) of the block at
 * (x, y, z), showing texture tile `tile` (TILE_* from blocktex.h). Side
 * faces show the tile upright: the tile's top edge along the block's top.
 * Every corner has the face's brightness. */
void mesh_face(MeshVertex out[MESH_FACE_VERTS], float x, float y, float z,
               int face, int tile);

/* The same with corner shadows: corner c (mesh_face_corner() order) gets
 * the face's brightness times mesh_ao_scale(ao[c]). The square is cut into
 * its two triangles along the diagonal whose two corners have the closer
 * levels (corners 0 and 2 unless |ao[0] - ao[2]| > |ao[1] - ao[3]|, then 1
 * and 3), so a corner that differs from the rest shades only its own
 * triangle and the shadow looks the same whichever way a face is turned. */
void mesh_face_ao(MeshVertex out[MESH_FACE_VERTS], float x, float y, float z,
                  int face, int tile, const unsigned char ao[4]);

/* The same with torch light: corner c gets t = lit[c] (mesh_face_ao() gives
 * every corner 0). The cut along a diagonal is chosen by the shadow levels
 * alone. */
void mesh_face_lit(MeshVertex out[MESH_FACE_VERTS], float x, float y, float z,
                   int face, int tile, const unsigned char ao[4], const float lit[4]);

/* Write a torch standing in the cell at (x, y, z): its +x, -x, top, +z and
 * -z faces in that order (MESH_TORCH_VERTS vertices), each counter-clockwise
 * from outside like a block's. The sides show the stick of TILE_TORCH
 * (BLOCKTEX_TORCH_* columns and rows) upright, the top shows its flame; every
 * corner has its face's brightness (no corner shadows) and t = 1, so the
 * torch glows. Returns MESH_TORCH_VERTS. */
int mesh_torch(MeshVertex out[MESH_TORCH_VERTS], float x, float y, float z);

/* A plant (row 4-03, block_is_plant()) is two crossed quads along the cell's
 * diagonals, each drawn from both sides (the GPU culls back faces): 4 faces,
 * MESH_PLANT_VERTS vertices, showing the whole of tile `tile`. Every corner
 * has brightness MESH_PLANT_SHADE and torch light t. Returns MESH_PLANT_VERTS. */
#define MESH_PLANT_FACES 4
#define MESH_PLANT_VERTS (MESH_PLANT_FACES * MESH_FACE_VERTS)
#define MESH_PLANT_SHADE 0.9f
int mesh_plant(MeshVertex out[MESH_PLANT_VERTS], float x, float y, float z, int tile, float t);

/* A ladder (row 5-10, block_is_ladder()) is one flat panel `gap` off its
 * wall, facing block_ladder_face() (the wall is the cell's other side),
 * drawn from both sides (the GPU culls back faces, and glass behind it
 * shows its back): 2 faces, the front first, each the whole of
 * TILE_LADDER. Every corner has its face's brightness (mesh_face_shade())
 * and torch light t. The world's ladders hang MESH_LADDER_GAP off their
 * walls; a held or dropped one is drawn through the middle (gap 0.5).
 * Returns MESH_LADDER_VERTS, or 0 for a block that is not a ladder. */
#define MESH_LADDER_GAP (1.0f / 16.0f)
#define MESH_LADDER_FACES 2
#define MESH_LADDER_VERTS (MESH_LADDER_FACES * MESH_FACE_VERTS)
int mesh_ladder(MeshVertex out[MESH_LADDER_VERTS], float x, float y, float z, int block, float gap,
                float t);

/* BLK-20: a vine is a ladder-like panel, MESH_LADDER_GAP off each wall in
 * walls (bits 1 << FACE_*, the sides with a block against them, vine.h),
 * facing out of it, each the whole of TILE_VINE, both sides drawn. Returns
 * the vertices made: MESH_LADDER_VERTS for each wall. */
#define MESH_VINE_VERTS (4 * MESH_LADDER_VERTS)
int mesh_vine(MeshVertex out[MESH_VINE_VERTS], float x, float y, float z, int walls, float t);

/* A door half (row 5-10, block_is_door()) is a box MESH_DOOR_THICK thick
 * against the side of its cell block_door_face() names, or through the
 * middle (middle true: a held or dropped one): 6 faces in FACE_* order,
 * each showing the part of TILE_DOOR_LOW (TILE_DOOR_TOP for the upper
 * half) its corners cover, the back one turned round so the handle is on
 * the same edge from both sides. Every corner has its face's brightness
 * and torch light t. Returns MESH_DOOR_VERTS, or 0 for a block that is
 * not a door. */
#define MESH_DOOR_THICK (3.0f / 16.0f)
#define MESH_DOOR_FACES 6
#define MESH_DOOR_VERTS (MESH_DOOR_FACES * MESH_FACE_VERTS)
int mesh_door(MeshVertex out[MESH_DOOR_VERTS], float x, float y, float z, int block, bool middle,
              float t);

/* A bed half (row 5-10, block_is_bed()) is a box MESH_BED_HIGH high over
 * its whole cell: 6 faces in FACE_* order, its top showing
 * TILE_BED_TOP_FOOT or TILE_BED_TOP_HEAD turned so the tile's top edge is
 * at the bed's head end, its sides the part of TILE_BED_SIDE they cover
 * (rows 7-15), its bottom planks. Every corner has its face's brightness
 * and torch light t. Returns MESH_BED_VERTS, or 0 for a block that is
 * not a bed. */
#define MESH_BED_HIGH (9.0f / 16.0f)
#define MESH_BED_FACES 6
#define MESH_BED_VERTS (MESH_BED_FACES * MESH_FACE_VERTS)
int mesh_bed(MeshVertex out[MESH_BED_VERTS], float x, float y, float z, int block, float t);

/* A rail (row 6-06, block_is_rail()) is one flat quad MESH_RAIL_HIGH over
 * the floor of its cell, drawn from above and from below, its tile turned
 * so the bars run between the rail's two ends (TILE_RAIL_CORNER's curve
 * from its bottom edge round to its right edge); an ascending rail's quad
 * climbs a whole block, from its low end to its high one. Every corner
 * has its face's brightness and torch light t. Returns MESH_RAIL_VERTS, or
 * 0 for a block that is not a rail. */
#define MESH_RAIL_HIGH (1.0f / 16.0f)
#define MESH_RAIL_FACES 2
#define MESH_RAIL_VERTS (MESH_RAIL_FACES * MESH_FACE_VERTS)
int mesh_rail(MeshVertex out[MESH_RAIL_VERTS], float x, float y, float z, int block, float t);

/* blk- group: a lantern (mesh_blk.c) stands in its cell as a box, x and z
 * 4/16 to 12/16, 10/16 high, under a cap 4/16 wide and 2/16 high: five
 * faces of each (no bottoms), in mesh_torch()'s order, the body first,
 * each showing its part of TILE_LANTERN; every corner glows (t = 1), as a
 * torch's does. Returns MESH_LANTERN_VERTS. */
#define MESH_LANTERN_FACES 10
#define MESH_LANTERN_VERTS (MESH_LANTERN_FACES * MESH_FACE_VERTS)
int mesh_lantern(MeshVertex out[MESH_LANTERN_VERTS], float x, float y, float z);

/* dye- group: a cocoa pod (mesh_blk.c, block_is_cocoa()) is a box 8/16
 * wide, 9/16 high (3/16 up) and MESH_COCOA_DEEP/16 deep (cocoa-: the ripe
 * one; the medium pod 6, 7 and 6, the small one 4, 5 and 4, on their own
 * tiles), standing 1/16 off
 * the jungle log one step back from the way it faces (block_cocoa_face()),
 * or through the middle (middle true: a held or dropped one): 6 faces in
 * FACE_* order, the sides showing the pod on TILE_COCOA, the ends its
 * middle. Every corner has its face's brightness and torch light t.
 * Returns MESH_COCOA_VERTS, or 0 for a block that is not a pod. Drawn
 * where a door is, so as many faces as a door. */
#define MESH_COCOA_DEEP 8
#define MESH_COCOA_FACES 6
#define MESH_COCOA_VERTS (MESH_COCOA_FACES * MESH_FACE_VERTS)
_Static_assert(MESH_COCOA_FACES == MESH_DOOR_FACES, "dye-: a pod counts as a door does");
int mesh_cocoa(MeshVertex out[MESH_COCOA_VERTS], float x, float y, float z, int block, bool middle,
               float t);

/* Write all six faces of a block (MESH_BLOCK_VERTS vertices), or a torch's
 * shape (mesh_torch()) for a torch, the crossed quads (mesh_plant()) for a
 * plant, the panel through the middle (mesh_ladder()) for a ladder and the
 * box through the middle (mesh_door()) for a door, the low box
 * (mesh_bed()) for a bed, its boxes (shape_mesh_item()) for a shaped
 * block. A grass top gets the plains tint (biome.h), as in a plains chunk.
 * Returns the number of vertices written (at most MESH_ITEM_VERTS): 0 for
 * air or a bad block. */
int mesh_block(MeshVertex *out, float x, float y, float z, int block);

#endif
