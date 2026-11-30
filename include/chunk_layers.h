#ifndef CHUNK_LAYERS_H
#define CHUNK_LAYERS_H

#include "chunk_mesh.h" /* Chunk, NB_COUNT */

/* The layers [*lo, *hi) of chunk c that can hold a seen face, so a mesh
 * need not walk all WORLD_HEIGHT of them (row 2-01; nb its neighbours, as
 * chunk_mesh.h has them). Above *hi there are no blocks; below *lo every
 * block is buried. Used by chunk_mesh.c and nothing else. */
void chunk_face_layers(const Chunk *c, const Chunk *const nb[NB_COUNT], int *lo, int *hi);

/* Is any of the four bytes of x at least k (0 <= k <= 128)? Exact for
 * every byte value 0 .. 255 (overnight 11-30: ids, block ids up to 255):
 * a byte with its top bit set is 128 or more, so at least k; for the rest,
 * its low seven bits plus 128 - k reach 128 exactly when the byte is at
 * least k, and at most 127 + 128 never carries into the next byte. Kept
 * here so the PC tests can try it on every byte. */
static inline bool chunk_any_at_least(uint32_t x, uint32_t k)
{
    const uint32_t ones = 0x01010101u;

    return ((x | ((x & ones * 127u) + ones * (128u - k))) & ones * 128u) != 0;
}

#endif
