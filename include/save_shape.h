#ifndef SAVE_SHAPE_H
#define SAVE_SHAPE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "chunk.h"

/* shp-: a chunk file's cell states (chunk_state.h), after its runs and
 * only when the chunk has any: 2 bytes how many, then for each 2 bytes
 * the cell (chunk.h's state_at) and 1 byte its state, low byte first,
 * cells rising. A chunk file saved before them (or of a chunk without
 * any) simply ends after its runs, and loads with none. */

/* The most bytes the section takes. */
#define SAVE_STATE_MAX (2 + 3 * CHUNK_STATE_MAX)

/* Write c's states to out (SAVE_STATE_MAX bytes); returns the bytes, 0
 * when it has none. */
size_t save_state_pack(const Chunk *c, uint8_t *out);

/* n bytes of the section into c (n 0: no states). False unless the count
 * fits n exactly, the cells rise and lie in the chunk and no state is 0. */
bool save_state_unpack(const uint8_t *in, size_t n, Chunk *c);

#endif
