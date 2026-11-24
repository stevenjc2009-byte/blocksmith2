#ifndef CHUNK_LAYERS_H
#define CHUNK_LAYERS_H

#include "chunk_mesh.h" /* Chunk, NB_COUNT */

/* The layers [*lo, *hi) of chunk c that can hold a seen face, so a mesh
 * need not walk all WORLD_HEIGHT of them (row 2-01; nb its neighbours, as
 * chunk_mesh.h has them). Above *hi there are no blocks; below *lo every
 * block is buried. Used by chunk_mesh.c and nothing else. */
void chunk_face_layers(const Chunk *c, const Chunk *const nb[NB_COUNT], int *lo, int *hi);

#endif
