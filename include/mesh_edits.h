#ifndef MESH_EDITS_H
#define MESH_EDITS_H

/* opt-mesh (12-02): the chunks an edit leaves to rebuild, one a frame.
 * A block edited on a chunk's edge touched up to four chunks
 * (world_touched_chunks(): its own, the one across x, across z, across the
 * corner) and meshes.c rebuilt them all at once: up to four whole chunks
 * in one frame. Now only the edited block's own chunk is rebuilt at once;
 * the others wait here, in the order world_touched_chunks() gave (the two
 * across a side, whose faces the edit can uncover, before the one across
 * the corner, whose corner shadows only change), and meshes_stream()
 * rebuilds the first one each frame. Until then they keep their old mesh,
 * drawn as it was: a face the edit uncovered on a side neighbour shows
 * the frame after (the second side, two frames after).
 *
 * A chunk waits once (another edit touching it again leaves it where it
 * is), and leaves when it is rebuilt at once for an edit of its own. Pure
 * C, so the PC tests can run it. */

#include <stdbool.h>

#include "world.h"

#define MESH_EDITS_MAX 16

typedef struct {
    int n;
    int at[MESH_EDITS_MAX][2]; /* chunk (cx, cz), first to rebuild first */
} MeshEdits;

void mesh_edits_clear(MeshEdits *q);

/* Chunk (cx, cz) to rebuild in a later frame. False, adding nothing, when
 * the list is full (then rebuild it at once, as before). */
bool mesh_edits_add(MeshEdits *q, int cx, int cz);

/* Chunk (cx, cz) was rebuilt: it waits no more. */
void mesh_edits_remove(MeshEdits *q, int cx, int cz);

/* The first waiting chunk, taken off the list; false when none waits. */
bool mesh_edits_take(MeshEdits *q, int at[2]);

/* An edit touched the n chunks in touched (world_touched_chunks() order,
 * its own first): the first is to rebuild now (taken off the list), the
 * rest are added to it. Writes those to rebuild now to now, in touched's
 * order, and returns how many: 1, more when the list is full, 0 when n
 * is 0. */
int mesh_edits_plan(MeshEdits *q, const int touched[WORLD_TOUCHED_MAX][2], int n,
                    int now[WORLD_TOUCHED_MAX][2]);

#endif
