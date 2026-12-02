#ifndef CHUNK_SUM_H
#define CHUNK_SUM_H

/* opt-mesh (12-02), OPT-8: a summary of a chunk's blocks for the light
 * code, kept instead of read from its 32 KB again for every light built:
 * one above its highest layer with any block (light_sky.c's top), and
 * which layers hold a block that gives light (block_emits_light(): torch,
 * lava, jack o'lantern, lantern, lit lamp, rift), for light.c's torches
 * and light_world.c's lights round an edit.
 *
 * Kept by the chunk's address in a small table, worked out when first
 * asked for and forgotten when the chunk's blocks change: chunk_set() and
 * chunk_clear() forget it, and world_load() once a chunk's blocks are in
 * (made or read). Code that writes a chunk's blocks[] straight (the world
 * made from the seed, before world_load() is done with it; tests) calls
 * chunk_sum_forget() after. Pure C, so the PC tests can run it. */

#include <stdbool.h>
#include <stdint.h>

#include "chunk.h"

typedef struct {
    int top;             /* one above the highest layer with any block; 0 if none */
    uint32_t emits[4];   /* bit y % 32 of emits[y / 32]: layer y holds a light */
} ChunkSum;

/* Chunk c's summary (worked out now if not kept). Valid till the next
 * change to c or call to chunk_sum_of(). */
const ChunkSum *chunk_sum_of(const Chunk *c);

/* Does layer y (0 .. WORLD_HEIGHT - 1) of the summary hold a light? */
static inline bool chunk_sum_emits(const ChunkSum *s, int y)
{
    return (s->emits[y >> 5] >> (y & 31) & 1u) != 0;
}

/* The lowest and highest layers in ylo .. yhi holding a light, to *lo and
 * *hi; false (both untouched) if none. */
bool chunk_sum_lights(const ChunkSum *s, int ylo, int yhi, int *lo, int *hi);

/* c's blocks changed: work its summary out again when next asked. */
void chunk_sum_forget(const Chunk *c);

/* How many summaries were worked out (not found kept): for the tests. */
long chunk_sum_made(void);

#endif
