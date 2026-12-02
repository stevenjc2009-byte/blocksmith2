#include "mapstore.h"

#include <stddef.h>

#include "block.h"
#include "world_coords.h"

/* The map's store of where the player has been (mapstore.h, row 7-04). */

static unsigned s_stamp; /* the last stamp given to any store */

static void mapstore_touch(MapStore *ms)
{
    ms->stamp = ++s_stamp;
}

void mapstore_init(MapStore *ms)
{
    ms->used = 0;
    ms->cx0 = 0;
    ms->cz0 = 0;
    ms->last = 0;
    mapstore_touch(ms);
}

void mapstore_center(MapStore *ms, int cx, int cz)
{
    ms->cx0 = cx;
    ms->cz0 = cz;
}

/* The index of chunk (cx, cz), or -1. */
static int index_of(const MapStore *ms, int cx, int cz)
{
    int i;

    if (ms->last < ms->used && ms->chunk[ms->last].cx == cx && ms->chunk[ms->last].cz == cz)
        return ms->last;
    for (i = 0; i < ms->used; i++)
        if (ms->chunk[i].cx == cx && ms->chunk[i].cz == cz)
            return i;
    return -1;
}

const MapChunk *mapstore_find(const MapStore *ms, int cx, int cz)
{
    int i = index_of(ms, cx, cz);

    return i < 0 ? NULL : &ms->chunk[i];
}

bool mapstore_column(const MapStore *ms, int x, int z, int *top, int *height)
{
    const MapChunk *m = mapstore_find(ms, block_to_chunk(x), block_to_chunk(z));
    int i = block_to_local(z) * CHUNK_SIZE + block_to_local(x);

    if (m == NULL)
        return false;
    *top = m->top[i];
    *height = m->height[i];
    return true;
}

/* The chunk farthest from the player's: the one to drop. */
static int farthest(const MapStore *ms)
{
    long best = -1;
    int i, pick = 0;

    for (i = 0; i < ms->used; i++) {
        long dx = ms->chunk[i].cx - ms->cx0, dz = ms->chunk[i].cz - ms->cz0;
        long d = dx * dx + dz * dz;

        if (d > best) {
            best = d;
            pick = i;
        }
    }
    return pick;
}

/* Column (lx, lz) of c: its top block and height, looking down from the
 * top until a block that is not air. */
static void scan(const Chunk *c, int lx, int lz, uint8_t *top, uint8_t *height)
{
    int y;

    for (y = WORLD_HEIGHT - 1; y >= 0; y--)
        if (c->blocks[y][lz][lx] != BLOCK_AIR) {
            *top = c->blocks[y][lz][lx];
            *height = (uint8_t)y;
            return;
        }
    *top = BLOCK_AIR;
    *height = 0;
}

void mapstore_record_chunk(MapStore *ms, const Chunk *c, int cx, int cz)
{
    MapChunk *m;
    int i = index_of(ms, cx, cz), lx, lz;

    if (i < 0) {
        i = ms->used < MAP_CHUNKS ? ms->used++ : farthest(ms);
        ms->chunk[i].cx = cx;
        ms->chunk[i].cz = cz;
    }
    ms->last = i;
    mapstore_touch(ms);
    m = &ms->chunk[i];
    for (lz = 0; lz < CHUNK_SIZE; lz++)
        for (lx = 0; lx < CHUNK_SIZE; lx++)
            scan(c, lx, lz, &m->top[lz * CHUNK_SIZE + lx], &m->height[lz * CHUNK_SIZE + lx]);
}

void mapstore_set_column(MapStore *ms, const Chunk *c, int cx, int cz, int lx, int y, int lz)
{
    int i = index_of(ms, cx, cz), k = lz * CHUNK_SIZE + lx;

    if (i < 0) {
        mapstore_record_chunk(ms, c, cx, cz);
        return;
    }
    ms->last = i;
    if (y >= ms->chunk[i].height[k]) { /* a change below the top cannot alter it */
        uint8_t top = ms->chunk[i].top[k], height = ms->chunk[i].height[k];

        scan(c, lx, lz, &ms->chunk[i].top[k], &ms->chunk[i].height[k]);
        if (ms->chunk[i].top[k] != top || ms->chunk[i].height[k] != height) /* flowing water: mostly not */
            mapstore_touch(ms);
    }
}
