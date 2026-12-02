#ifndef MESHES_BUILD_H
#define MESHES_BUILD_H

/* oom- (12-01): building one of a chunk's meshes into linear memory, for
 * meshes.c: the memory comes from room() (meshes.c, through mesh_pool.h).
 * 3DS calls, so not in the PC tests. */

#include <stdbool.h>
#include <stddef.h>

#include "chunk_mesh.h"
#include "mesh_pack.h"

/* What a build came to: built, no room for it (the chunk is left undrawn
 * for now), or built wrong (count and build disagree: a bug). */
enum { MESHES_BUILT, MESHES_NO_ROOM, MESHES_BROKEN };

/* bytes of linear memory for chunk (cx, cz)'s mesh, or NULL. */
typedef void *(*MeshesRoomFn)(size_t bytes, int cx, int cz);
typedef int (*MeshesCountFn)(const Chunk *c, const Chunk *const nb[NB_COUNT]);
typedef int (*MeshesBuildFn)(const Chunk *c, const Chunk *const nb[NB_COUNT], PackedVertex *out,
                             int max_faces);

/* Count and build one of chunk (cx, cz)'s meshes into *v (left NULL when
 * it has no faces), *n vertices, packed (OPT-12). */
int meshes_build_packed(PackedVertex **v, int *n, const Chunk *c, const Chunk *const nb[NB_COUNT],
                        int cx, int cz, MeshesCountFn count, MeshesBuildFn build,
                        MeshesRoomFn room);

#endif
