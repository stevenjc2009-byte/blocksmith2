#ifndef CHUNK_MESH_H
#define CHUNK_MESH_H

#include <stdbool.h>

#include "chunk.h"
#include "mesh.h"

/* Triangles for a whole chunk, skipping every face nobody can see: a face
 * is drawn only when the cell next to it is not opaque (block_opaque(): air,
 * a torch, water, a plant or glass), except that a face of glass beside
 * glass is not drawn either (row 5-10). A torch is drawn as its stick (mesh_torch(), all five
 * faces, whatever is round it), after the faces of the blocks before it in
 * the walk. Water has none here: it has its own mesh (water_mesh.h, row
 * 4-01), drawn after this one.
 *
 * The cell next to a face:
 * - below the world (y < 0) counts as solid, so the bottom layer has no
 *   bottom faces;
 * - above the world (y >= WORLD_HEIGHT) counts as air;
 * - past the chunk's side (or corner) it is the neighbour chunk's block, or
 *   air when that neighbour is NULL (or the whole list is NULL).
 *
 * Biome tint (row 4-02): the top face of a BLOCK_GRASS cell has its vertex
 * r,g,b multiplied by biome_grass_rgb() of the column's biome (c->biome),
 * faded over a few columns where biomes meet (grass_tint.h),
 * so the lightened grass tile reads green in a forest, yellow in a savanna,
 * dark in a swamp. Side and bottom faces and other blocks are not tinted.
 *
 * Corner shadows (roadmap row 3-01): each corner of a seen face gets a
 * shadow level (mesh.h mesh_face_ao()) from the cells round it in the layer
 * just outside the face (the layer the face looks into). In that layer the
 * corner touches four cells: the one in front of the face (air, or the face
 * would not be seen), two that share an edge with it (the sides) and one
 * across the corner. Both sides solid: level 0; else MESH_AO_OPEN less one
 * for each of the three that is solid. Cells are judged solid by the same
 * rules as above, so a corner on a chunk's corner looks into the chunk
 * across that corner too; here solid means opaque (glass shades nothing).
 *
 * Torch light (row 3-03): each corner of a seen face gets t (mesh.h) from
 * the same four cells: the average of light_brightness() of their levels
 * (light.h), over the cell in front and those of the other three that are
 * not solid, leaving out the one across the corner when both sides are
 * solid (as for the shadow). Summed in that order (front, the side across
 * the face's first axis, the second, the corner), then divided by how
 * many. No torch near the chunk: every t is 0.
 *
 * Neighbour list order: */
enum {
    NB_POS_X, /* the chunk to the east */
    NB_NEG_X, /* west */
    NB_POS_Z, /* south */
    NB_NEG_Z, /* north */
    NB_SIDES, /* the four across a side come first */
    NB_POS_X_POS_Z = NB_SIDES, /* south-east: the four across a corner, for corner shadows */
    NB_NEG_X_POS_Z,            /* south-west */
    NB_POS_X_NEG_Z,            /* north-east */
    NB_NEG_X_NEG_Z,            /* north-west */
    NB_COUNT
};

/* Is this face (FACE_*) of the block at local (x, y, z) seen? */
bool chunk_face_visible(const Chunk *c, const Chunk *const nb[NB_COUNT],
                        int x, int y, int z, int face);

/* How many faces chunk_mesh_build() will write. */
int chunk_mesh_count(const Chunk *c, const Chunk *const nb[NB_COUNT]);

/* Write the seen faces (MESH_FACE_VERTS vertices each), going up through y,
 * then z, then x, faces in FACE_* order. A block at local (x, y, z) is drawn
 * at world (ox + x, y, oz + z). Returns the number of vertices written, or
 * -1 if they would not fit in max_verts (nothing past max_verts is
 * touched). */
int chunk_mesh_build(const Chunk *c, const Chunk *const nb[NB_COUNT], float ox, float oz,
                     MeshVertex *out, int max_verts);

/* fps- (12-01): the same for face layers lo .. hi - 1 only (chunk_mesh_all.c
 * calls these for chunk_face_layers()' layers): the layers of a chunk built
 * one band after another come out as chunk_mesh_build() writes them. With
 * reuse, the build takes the last light worked out (light_reuse()) when it
 * stands; only the caller knows no block changed since. mesh_job.h. */
int chunk_mesh_count_rows(const Chunk *c, const Chunk *const nb[NB_COUNT], int lo, int hi);
int chunk_mesh_build_rows(const Chunk *c, const Chunk *const nb[NB_COUNT], float ox, float oz,
                          MeshVertex *out, int max_verts, int lo, int hi, bool reuse);

#endif
