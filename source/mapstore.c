#include "mapstore.h"

#include <stddef.h>
#include <string.h>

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
    ms->far_used = 0;
    memset(ms->far_head, 0, sizeof ms->far_head);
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

/* The coarse chunks: a hash of (cx, cz) picks a chain of indexes (far_head,
 * far_next), so a lookup is a few steps, not 4096. */
static unsigned far_hash(int cx, int cz)
{
    return ((unsigned)cx * 73856093u ^ (unsigned)cz * 19349663u) & (MAP_FAR_HASH - 1);
}

/* The index of coarse chunk (cx, cz), or -1. */
static int far_index(const MapStore *ms, int cx, int cz)
{
    int i = (int)ms->far_head[far_hash(cx, cz)] - 1;

    while (i >= 0 && !(ms->far[i].cx == cx && ms->far[i].cz == cz))
        i = (int)ms->far_next[i] - 1;
    return i;
}

/* far[i] out of its chain (by the key it holds now) and into the chain of
 * the key it holds now. */
static void far_unlink(MapStore *ms, int i)
{
    uint16_t *p = &ms->far_head[far_hash(ms->far[i].cx, ms->far[i].cz)];

    while (*p != (uint16_t)(i + 1))
        p = &ms->far_next[*p - 1];
    *p = ms->far_next[i];
}

static void far_link(MapStore *ms, int i)
{
    uint16_t *head = &ms->far_head[far_hash(ms->far[i].cx, ms->far[i].cz)];

    ms->far_next[i] = *head;
    *head = (uint16_t)(i + 1);
}

/* Coarse chunk (cx, cz) forgotten, if kept (the last one takes its place). */
static void far_drop(MapStore *ms, int cx, int cz)
{
    int i = far_index(ms, cx, cz), last;

    if (i < 0)
        return;
    far_unlink(ms, i);
    last = --ms->far_used;
    if (i != last) {
        far_unlink(ms, last);
        ms->far[i] = ms->far[last];
        far_link(ms, i);
    }
}

/* The coarse chunk farthest from the player's: the one to drop. */
static int far_farthest(const MapStore *ms)
{
    long best = -1;
    int i, pick = 0;

    for (i = 0; i < ms->far_used; i++) {
        long dx = ms->far[i].cx - ms->cx0, dz = ms->far[i].cz - ms->cz0;
        long d = dx * dx + dz * dz;

        if (d > best) {
            best = d;
            pick = i;
        }
    }
    return pick;
}

/* Coarse chunk (cx, cz)'s record: the one it has, or a new one (the
 * farthest's place if every one is used). */
static MapFar *far_slot(MapStore *ms, int cx, int cz)
{
    int i = far_index(ms, cx, cz);

    if (i < 0) {
        if (ms->far_used < MAP_FAR_CHUNKS) {
            i = ms->far_used++;
        } else {
            i = far_farthest(ms);
            far_unlink(ms, i);
        }
        ms->far[i].cx = cx;
        ms->far[i].cz = cz;
        far_link(ms, i);
    }
    return &ms->far[i];
}

/* Chunk m, leaving the full tier, kept coarse. */
static void demote(MapStore *ms, const MapChunk *m)
{
    MapFar *f = far_slot(ms, m->cx, m->cz);
    int sx, sz;

    for (sz = 0; sz < MAP_FAR_SIDE; sz++)
        for (sx = 0; sx < MAP_FAR_SIDE; sx++) {
            int k = (sz * MAP_FAR_STEP + MAP_FAR_STEP / 2) * CHUNK_SIZE + sx * MAP_FAR_STEP + MAP_FAR_STEP / 2;

            f->top[sz * MAP_FAR_SIDE + sx] = m->top[k];
            f->height[sz * MAP_FAR_SIDE + sx] = m->height[k];
        }
}

const MapFar *mapstore_find_far(const MapStore *ms, int cx, int cz)
{
    int i = far_index(ms, cx, cz);

    return i < 0 ? NULL : &ms->far[i];
}

void mapstore_far_column(const MapFar *f, int lx, int lz, int *top, int *height)
{
    int k = (lz / MAP_FAR_STEP) * MAP_FAR_SIDE + lx / MAP_FAR_STEP;

    *top = f->top[k];
    *height = f->height[k];
}

bool mapstore_column(const MapStore *ms, int x, int z, int *top, int *height)
{
    const MapChunk *m = mapstore_find(ms, block_to_chunk(x), block_to_chunk(z));
    const MapFar *f;
    int i = block_to_local(z) * CHUNK_SIZE + block_to_local(x);

    if (m != NULL) {
        *top = m->top[i];
        *height = m->height[i];
        return true;
    }
    f = mapstore_find_far(ms, block_to_chunk(x), block_to_chunk(z));
    if (f == NULL)
        return false;
    mapstore_far_column(f, block_to_local(x), block_to_local(z), top, height);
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

void mapstore_load_chunk(MapStore *ms, int cx, int cz, const uint8_t top[MAP_COLUMNS],
                         const uint8_t height[MAP_COLUMNS])
{
    int i = index_of(ms, cx, cz);

    if (i < 0) {
        far_drop(ms, cx, cz); /* seen again in full: no coarse copy */
        if (ms->used < MAP_CHUNKS) {
            i = ms->used++;
        } else {
            i = farthest(ms);
            demote(ms, &ms->chunk[i]); /* not forgotten: kept coarse */
        }
        ms->chunk[i].cx = cx;
        ms->chunk[i].cz = cz;
    }
    ms->last = i;
    mapstore_touch(ms);
    memcpy(ms->chunk[i].top, top, MAP_COLUMNS);
    memcpy(ms->chunk[i].height, height, MAP_COLUMNS);
}

bool mapstore_load_far(MapStore *ms, int cx, int cz, const uint8_t top[MAP_FAR_COLUMNS],
                       const uint8_t height[MAP_FAR_COLUMNS])
{
    MapFar *f;

    if (index_of(ms, cx, cz) >= 0 || (far_index(ms, cx, cz) < 0 && ms->far_used >= MAP_FAR_CHUNKS))
        return false;
    f = far_slot(ms, cx, cz);
    memcpy(f->top, top, MAP_FAR_COLUMNS);
    memcpy(f->height, height, MAP_FAR_COLUMNS);
    mapstore_touch(ms);
    return true;
}

void mapstore_record_chunk(MapStore *ms, const Chunk *c, int cx, int cz)
{
    uint8_t top[MAP_COLUMNS], height[MAP_COLUMNS];
    int lx, lz;

    for (lz = 0; lz < CHUNK_SIZE; lz++)
        for (lx = 0; lx < CHUNK_SIZE; lx++)
            scan(c, lx, lz, &top[lz * CHUNK_SIZE + lx], &height[lz * CHUNK_SIZE + lx]);
    mapstore_load_chunk(ms, cx, cz, top, height);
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
