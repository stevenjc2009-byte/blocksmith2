#ifndef MESH_POOL_H
#define MESH_POOL_H

/* oom- (12-01): room in linear memory for the world's chunk meshes
 * (meshes.c), so the game never quits for want of it. Before, a mesh that
 * did not fit ended the game: in a forest at view 3, 49 meshes had taken
 * 29.4 MB of the 32 MB, and the free 1.2 MB was in pieces too small for the
 * next 0.89 MB. Meshes are packed now (mesh_pack.h), so they fit with room
 * to spare; this is what happens if one still does not:
 * - a mesh only takes memory while MESH_POOL_RESERVE stays free besides,
 *   for the other things drawn (creatures, clouds, the hand) that take
 *   theirs when first needed;
 * - short of that, the built mesh farthest from the player's chunk is
 *   freed, and so on, but only meshes strictly farther than the one
 *   wanted (ring, then straight-line distance, stream.h), so two chunks
 *   never take each other's room in turn;
 * - nothing farther left: the mesh is not made (meshes.c leaves that chunk
 *   undrawn until the player's chunk changes, then tries again).
 * Pure C, so the PC tests can run it: the memory and the meshes are
 * reached through MeshPoolOps. */

#include <stdbool.h>
#include <stddef.h>

#include "world.h"

#define MESH_POOL_RESERVE (1024 * 1024)

typedef struct {
    void *ctx;
    void *(*alloc)(void *ctx, size_t bytes); /* NULL when it does not fit */
    size_t (*space)(void *ctx);              /* bytes free (maybe in pieces) */
    /* Does slot [j][i] hold meshes? If so, of chunk (*cx, *cz). */
    bool (*holds)(void *ctx, int i, int j, int *cx, int *cz);
    void (*evict)(void *ctx, int i, int j); /* free slot [j][i]'s meshes */
} MeshPoolOps;

/* Is chunk (ax, az) strictly farther from the player's chunk (pcx, pcz)
 * than chunk (bx, bz): a further ring, or the same ring and further in a
 * straight line? */
bool mesh_pool_farther(int ax, int az, int bx, int bz, int pcx, int pcz);

/* The slot (j * WORLD_SLOTS + i) whose meshes go first to make room for
 * chunk (cx, cz)'s: the farthest from (pcx, pcz) of those strictly farther
 * than (cx, cz), the first in reading order of equals; -1 if none. */
int mesh_pool_victim(const MeshPoolOps *ops, int pcx, int pcz, int cx, int cz);

/* bytes of memory for chunk (cx, cz)'s mesh, the player in chunk (pcx,
 * pcz), freeing farther meshes for it as above; NULL if it still does not
 * fit. opt-mesh (12-02): the slots are read once (ops->holds() 361 times),
 * not once for each mesh freed; the meshes freed, and their order, are
 * mesh_pool_victim()'s, again and again. */
void *mesh_pool_alloc(const MeshPoolOps *ops, size_t bytes, int pcx, int pcz, int cx, int cz);

#endif
