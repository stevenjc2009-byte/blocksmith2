#ifndef MAPSTORE_H
#define MAPSTORE_H

#include <stdbool.h>
#include <stdint.h>

#include "chunk.h"

/* Where the player has been (roadmap row 7-04, the live map). For every
 * chunk the world has loaded, it keeps the top block and its height of each
 * of the chunk's 16 x 16 columns: 512 bytes a chunk. The map tab draws from
 * it (maptab.h), and it is saved as map.dat (save_map.h). Pure C, no 3DS
 * calls, so the PC tests run it.
 *
 * Fixed room for MAP_CHUNKS chunks, no allocation. When it is full, a new
 * chunk takes the place of the one farthest from the player's chunk
 * (mapstore_center()). A chunk is recorded when it is loaded or made
 * (world_load()) and a column again when a block in it changes
 * (world_set()): the world calls this itself once it is given a store
 * (world_set_map()). Recording a chunk looks down each column from the top
 * until the first block that is not air: once per chunk load, never per
 * frame. */

#define MAP_CHUNKS 1024
#define MAP_COLUMNS (CHUNK_SIZE * CHUNK_SIZE)

typedef struct {
    int cx, cz;
    uint8_t top[MAP_COLUMNS];    /* [z * 16 + x]: the top block's id; BLOCK_AIR: all air */
    uint8_t height[MAP_COLUMNS]; /* its y (0 for an all-air column) */
} MapChunk;

typedef struct {
    MapChunk chunk[MAP_CHUNKS]; /* the first `used` are in use */
    int used;
    int cx0, cz0; /* the player's chunk, for the dropping */
    int last;     /* the chunk found last: tried first */
    unsigned stamp; /* new (never used before) each time what is stored may have changed: the map's
                     * drawing is kept till it does (maptab_draw.c); mapstore_init() gives one too */
} MapStore;

/* Nothing seen yet; the player's chunk (0, 0). */
void mapstore_init(MapStore *ms);

/* The player is in chunk (cx, cz): the chunk farthest from it goes first
 * when the store is full. */
void mapstore_center(MapStore *ms, int cx, int cz);

/* Note chunk c, which is chunk (cx, cz): all 256 of its columns. A chunk
 * seen before is written over. */
void mapstore_record_chunk(MapStore *ms, const Chunk *c, int cx, int cz);

/* The block at local (lx, y, lz) of chunk c (chunk (cx, cz)) changed: look
 * at its column again, if the change can alter its top (the change is at or
 * above it). A chunk not stored yet is recorded whole. */
void mapstore_set_column(MapStore *ms, const Chunk *c, int cx, int cz, int lx, int y, int lz);

/* Chunk (cx, cz)'s columns, or NULL if it was never seen. */
const MapChunk *mapstore_find(const MapStore *ms, int cx, int cz);

/* The column at world (x, z): true if its chunk was seen, with its top block
 * and height. */
bool mapstore_column(const MapStore *ms, int x, int z, int *top, int *height);

#endif
