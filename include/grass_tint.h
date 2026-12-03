#ifndef GRASS_TINT_H
#define GRASS_TINT_H

#include "chunk.h"
#include "chunk_mesh.h"
#include "mesh.h"

/* The colour of grass tops, softened where two biomes meet (v0.4.0). Each
 * corner of a grass top takes the average grass colour of the columns round
 * it, GRASS_TINT_REACH each way, so a border is a few blocks of fading
 * instead of a hard line. Corners are shared by the four tops round them,
 * in other chunks too, so nothing shows a seam. A column in a chunk that is
 * not loaded counts as the nearest column of this one. */
#define GRASS_TINT_REACH 2 /* columns each side of a corner */

/* Get ready for the tops of chunk c, neighbours nb (NB_* order; NULL: none).
 * Costs little when the chunk and its rim are all one biome. */
void grass_tint_start(const Chunk *c, const Chunk *const nb[NB_COUNT]);

/* The colour of the corner at local (x, z), each 0 .. CHUNK_SIZE. */
void grass_tint_corner(int x, int z, float rgb[3]);

/* Tint the grass top drawn for the block whose low corner is world
 * (wx, wz), local (x, z). */
void grass_tint_face(MeshVertex v[MESH_FACE_VERTS], float wx, float wz, int x, int z);

#endif
