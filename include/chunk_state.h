#ifndef CHUNK_STATE_H
#define CHUNK_STATE_H

#include <stdbool.h>

#include "chunk.h"

/* shp-: each cell's state, a byte beside its block for the shaped blocks
 * (shape.h: which way, which half, open or shut), 0 unless set. Kept as a
 * short sorted list in the chunk (chunk.h), so a chunk with no shaped
 * blocks costs two bytes more and nothing else; up to CHUNK_STATE_MAX
 * cells a chunk. Saved with the chunk's blocks (save_shape.h). A cell's
 * state is dropped when its block changes (chunk_set()). */

/* No cell has a state: the list emptied, every unused entry 0 too, so two
 * chunks of the same blocks and states are the same bytes. */
void chunk_state_clear(Chunk *c);

/* The state at a local position; 0 outside the chunk or with none set. */
int chunk_state(const Chunk *c, int x, int y, int z);

/* Set it (0 to 255; 0 forgets it). False, and nothing changes, outside the
 * chunk, for a value out of range, or when CHUNK_STATE_MAX cells already
 * hold one and this one is new. */
bool chunk_state_set(Chunk *c, int x, int y, int z, int state);

#endif
