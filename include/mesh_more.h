#ifndef MESH_MORE_H
#define MESH_MORE_H

#include "mesh.h"

/* Mesh parts of the v0.4.0 blocks (more_blk.h), apart from mesh.h for its
 * length. Pure C. */

/* Turn a face's tile a quarter round: what ran up it now runs across it. */
void mesh_turn_uv(MeshVertex v[MESH_FACE_VERTS], int tile);

#endif
