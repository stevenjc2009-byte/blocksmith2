#ifndef WATER_MESH_H
#define WATER_MESH_H

#include "chunk.h"
#include "chunk_mesh.h"
#include "mesh.h"
#include "mesh_pack.h"

/* The water's triangles for a whole chunk (roadmap row 4-01), apart from
 * the solid mesh (chunk_mesh.h leaves water out) so they can be drawn after
 * it, blended. Pure C, so the PC tests can run it.
 *
 * Water is every kind (block_is_water(): the still source and, row 4-04,
 * flowing and falling water). The cell next to a face of a water cell is
 * water, solid (block_solid(), or below the world) or open (air, a torch,
 * above the world, or in a missing neighbour chunk; neighbours as
 * chunk_mesh.h: the four across a side, and the four across a corner for
 * the corner heights below). A water cell gets:
 * - a side or bottom face where that cell is open (none against water,
 *   none against a solid block);
 * - a top face where the cell above is not water (open or solid).
 *
 * Height: a water cell with water above fills its cell; any other is
 * WATER_TOP high (water.h): its top face at y + WATER_TOP, its sides from y
 * to y + WATER_TOP showing the tile's bottom WATER_TOP_TEXELS rows, so the
 * ripples are not squeezed. Full-height sides, tops and bottoms show the
 * whole of TILE_WATER.
 *
 * Flowing water (row 4-04) slopes. A cell's own height is water_height()
 * (water.h: level n is (8 - n) / 9, the source WATER_TOP, falling water
 * full), but a top corner is shared by the up to four cells round it, so
 * its height is worked out from them, the same for each, so cells side by
 * side meet with no gap, across chunk edges too: 1 (the cell's top) if any
 * water cell round it has water above it; WATER_TOP if every water cell
 * round it, at its layer and the one above, is a source (so a still sea
 * stays exactly as row 4-01 drew it); else the plain average of
 * water_height() over the water cells round it (air and solid blocks left
 * out). A cell with water above fills its cell whatever its kind. Sides go
 * from y up to the two corners' heights over them; their texture is the
 * tile's bottom rows, as many as the face is tall. A chunk with no flowing
 * or falling water in it or round it is drawn exactly as row 4-01 did.
 *
 * Texture (overnight 11-30: water): a top whose corners are not all one
 * height shows flowing water's tile (TILE_WATER_FLOW) turned so its
 * streaks run downhill (water_look.h); the sides of flowing and falling
 * water show it upright, its streaks pouring down; flat tops, bottoms and
 * the sides of still water show TILE_WATER, as before. Both tiles move
 * (water_anim.h) with no rebuild.
 *
 * Light: every corner gets its face's brightness (mesh_face_shade(), no
 * corner shadows) and torch light t = light_brightness() of the water
 * cell's own level (light.h); day and night come from the shader, as for
 * every mesh.
 *
 * Corners go in mesh_face_corner() order, cut along corners 0 and 2
 * (triangles 0 1 2 and 0 2 3), counter-clockwise from outside like a
 * block's. */

/* How many faces water_mesh_build() will write. */
int water_mesh_count(const Chunk *c, const Chunk *const nb[NB_COUNT]);

/* Write the water's faces (MESH_FACE_VERTS vertices each), going up through
 * y, then z, then x, faces in FACE_* order. A cell at local (x, y, z) is
 * drawn at world (ox + x, y, oz + z). Returns the number of vertices
 * written, or -1 if they would not fit in max_verts (nothing past
 * max_verts is touched). */
int water_mesh_build(const Chunk *c, const Chunk *const nb[NB_COUNT], float ox, float oz,
                     MeshVertex *out, int max_verts);

/* OPT-12 (12-02): the same faces in the same order, packed (mesh_pack.h) as
 * they are built, MESH_QUAD_VERTS vertices each from the chunk's own
 * corner: what the game draws. Returns the number of faces, or -1 if they
 * would not fit in max_faces. A height comes back within a 256th of a
 * block, the same in every chunk. */
int water_mesh_packed(const Chunk *c, const Chunk *const nb[NB_COUNT], PackedVertex *out,
                      int max_faces);

/* fxp- (12-01): water_mesh_packed(), the same vertices, but with the torch
 * and sky light that chunk_mesh_build() of the same chunk worked out just
 * before, when they take in the water's rows (light_reuse(),
 * light_sky_reuse()), instead of working them out again. Only straight
 * after light_forget() and light_sky_forget(), then the blocks' mesh, with
 * no block changed between (mesh_job.c). */
int water_mesh_packed_after(const Chunk *c, const Chunk *const nb[NB_COUNT], PackedVertex *out,
                            int max_faces);

#endif
