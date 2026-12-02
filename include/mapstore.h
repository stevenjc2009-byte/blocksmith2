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
 * Two tiers, fixed room, no allocation. The MAP_CHUNKS chunks nearest the
 * player's chunk (mapstore_center()) are kept in full. When that is full, a
 * new chunk takes the place of the one farthest away, which is not lost: it
 * is kept coarse (MapFar: MAP_FAR_SIDE x MAP_FAR_SIDE samples of it, 40
 * bytes), room for MAP_FAR_CHUNKS of those, and only past that does the
 * farthest coarse one go. A coarse chunk seen again is recorded in full
 * again. The map reads both (mapstore_column(), mapstore_find_far()). A chunk is recorded when it is loaded or made
 * (world_load()) and a column again when a block in it changes
 * (world_set()): the world calls this itself once it is given a store
 * (world_set_map()). Recording a chunk looks down each column from the top
 * until the first block that is not air: once per chunk load, never per
 * frame. */

#define MAP_CHUNKS 768 /* in full (512 bytes each; it was 1024) */
#define MAP_COLUMNS (CHUNK_SIZE * CHUNK_SIZE)
#define MAP_FAR_CHUNKS 3072 /* coarse */
#define MAP_FAR_SIDE 4      /* samples across a coarse chunk.. */
#define MAP_FAR_COLUMNS (MAP_FAR_SIDE * MAP_FAR_SIDE)
#define MAP_FAR_STEP (CHUNK_SIZE / MAP_FAR_SIDE) /* ..each standing for this many columns across */
#define MAP_FAR_HASH 2048 /* a power of two: the coarse chunks' lookup chains */

typedef struct {
    int cx, cz;
    uint8_t top[MAP_COLUMNS];    /* [z * 16 + x]: the top block's id; BLOCK_AIR: all air */
    uint8_t height[MAP_COLUMNS]; /* its y (0 for an all-air column) */
} MapChunk;

/* A chunk kept coarse: every MAP_FAR_STEP-th column's top block and height
 * (the middle one of its square), [(lz / STEP) * SIDE + lx / STEP]. */
typedef struct {
    int cx, cz;
    uint8_t top[MAP_FAR_COLUMNS];
    uint8_t height[MAP_FAR_COLUMNS];
} MapFar;

typedef struct {
    MapChunk chunk[MAP_CHUNKS]; /* the first `used` are in use */
    int used;
    MapFar far[MAP_FAR_CHUNKS]; /* the first far_used are in use */
    int far_used;
    uint16_t far_head[MAP_FAR_HASH]; /* the chain of coarse chunks that hash here: index + 1, 0 none.. */
    uint16_t far_next[MAP_FAR_CHUNKS]; /* ..and the next in the chain */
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

/* Chunk (cx, cz)'s columns, or NULL if it is not kept in full (it may be
 * kept coarse: mapstore_find_far()). */
const MapChunk *mapstore_find(const MapStore *ms, int cx, int cz);

/* Chunk (cx, cz) kept coarse, or NULL (not seen, or kept in full). */
const MapFar *mapstore_find_far(const MapStore *ms, int cx, int cz);

/* The top block and height of local column (lx, lz) of a coarse chunk. */
void mapstore_far_column(const MapFar *f, int lx, int lz, int *top, int *height);

/* A chunk read from a file: its 256 tops and heights as record_chunk() would
 * have made them, put in full if there is room, else the farthest goes
 * coarse as ever. mapstore_load_far() puts a coarse chunk (16 tops and
 * heights) in, if there is room: false if not. */
void mapstore_load_chunk(MapStore *ms, int cx, int cz, const uint8_t top[MAP_COLUMNS],
                         const uint8_t height[MAP_COLUMNS]);
bool mapstore_load_far(MapStore *ms, int cx, int cz, const uint8_t top[MAP_FAR_COLUMNS],
                       const uint8_t height[MAP_FAR_COLUMNS]);

/* The column at world (x, z): true if its chunk was seen (in full or
 * coarse), with its top block and height. */
bool mapstore_column(const MapStore *ms, int x, int z, int *top, int *height);

#endif
