#include "srv.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "block.h"
#include "chunk.h"
#include "chunk_state.h"
#include "net_buf.h"
#include "save.h"
#include "world_coords.h"

/* mp-: every block edit the server's world has had (srv.h's SrvEdits), a
 * chunk at a time in an open hash that grows. On disk a region file of
 * SRV_REGION x SRV_REGION chunks, regions/r.<rx>.<rz>.dat:
 *   "BS2E" u32 magic, u32 chunks, then each chunk: i32 cx, i32 cz, u32 n,
 *   n x (u16 cell, u8 block, u8 state); then a u32 CRC of all before it.
 * Read the first time any of its chunks is wanted, written whole (temp
 * then rename) when one of its chunks changed. */

#define SRV_REGION 32
#define EDITS_MAGIC 0x45325342u /* "BS2E" */

static int floor_div(int v, int d)
{
    return v >= 0 ? v / d : -((-v + d - 1) / d);
}

static unsigned hash(int32_t cx, int32_t cz, int cap)
{
    uint32_t h = (uint32_t)cx * 73856093u ^ (uint32_t)cz * 19349663u;

    return (h ^ (h >> 13)) % (unsigned)cap;
}

static SrvChunk *slot_find(SrvEdits *e, int32_t cx, int32_t cz, bool make);

/* A slot holds a chunk once cap is not 0 (-1 until its first edit). */
static bool held(const SrvChunk *c)
{
    return c->cap != 0;
}

/* Twice the room, every chunk moved to its new home. */
static bool grow(SrvEdits *e)
{
    int old_cap = e->cap, i, cap = e->cap ? e->cap * 2 : 256;
    SrvChunk *old = e->c, *c = calloc((size_t)cap, sizeof *c);

    if (!c)
        return false;
    e->c = c;
    e->cap = cap;
    e->used = 0;
    for (i = 0; i < old_cap; i++)
        if (held(&old[i])) {
            SrvChunk *to = slot_find(e, old[i].cx, old[i].cz, true);

            *to = old[i];
        }
    free(old);
    return true;
}

static SrvChunk *slot_find(SrvEdits *e, int32_t cx, int32_t cz, bool make)
{
    unsigned i, k;

    if (make && (e->cap == 0 || (e->used + 1) * 4 > e->cap * 3) && !grow(e))
        return NULL;
    if (e->cap == 0)
        return NULL;
    i = hash(cx, cz, e->cap);
    for (k = 0; k < (unsigned)e->cap; k++, i = (i + 1) % (unsigned)e->cap) {
        SrvChunk *c = &e->c[i];

        if (!held(c)) {
            if (!make)
                return NULL;
            memset(c, 0, sizeof *c);
            c->cx = cx;
            c->cz = cz;
            c->cap = -1;
            e->used++;
            return c;
        }
        if (c->cx == cx && c->cz == cz)
            return c;
    }
    return NULL;
}

static bool put(SrvEdits *e, SrvChunk *c, const NetCellEdit *ce)
{
    int lo = 0, hi = c->n;

    while (lo < hi) {
        int mid = (lo + hi) / 2;

        if (c->e[mid].cell < ce->cell)
            lo = mid + 1;
        else
            hi = mid;
    }
    if (lo < c->n && c->e[lo].cell == ce->cell) {
        c->e[lo] = *ce;
        return true;
    }
    if (c->n >= (c->cap > 0 ? c->cap : 0)) {
        int cap = c->cap > 0 ? c->cap * 2 : 8;
        NetCellEdit *g;

        if (cap > NET_CELLS)
            cap = NET_CELLS;
        if (c->n >= cap)
            return false;
        g = realloc(c->e, (size_t)cap * sizeof *g);
        if (!g)
            return false;
        c->e = g;
        c->cap = cap;
    }
    memmove(c->e + lo + 1, c->e + lo, (size_t)(c->n - lo) * sizeof *c->e);
    c->e[lo] = *ce;
    c->n++;
    e->cells++;
    return true;
}

static void region_path(const SrvEdits *e, int rx, int rz, char *out, int cap)
{
    snprintf(out, (size_t)cap, "%s/r.%d.%d.dat", e->dir, rx, rz);
}

/* Read region (rx, rz) into the hash, once. */
static void region_load(SrvEdits *e, int rx, int rz)
{
    char path[300];
    uint8_t *data;
    long n;
    int i;
    NetR r;
    uint32_t chunks, k;

    for (i = 0; i < e->regions_n; i++)
        if (e->regions[2 * i] == rx && e->regions[2 * i + 1] == rz)
            return;
    if (e->regions_n == e->regions_cap) {
        int cap = e->regions_cap ? e->regions_cap * 2 : 16;
        int32_t *g = realloc(e->regions, (size_t)cap * 2 * sizeof *g);

        if (!g)
            return;
        e->regions = g;
        e->regions_cap = cap;
    }
    e->regions[2 * e->regions_n] = rx;
    e->regions[2 * e->regions_n + 1] = rz;
    e->regions_n++;
    region_path(e, rx, rz, path, sizeof path);
    data = srv_read_file(path, &n);
    if (!data)
        return;
    if (n < 12 || save_crc32(data, (size_t)(n - 4)) !=
                      (uint32_t)(data[n - 4] | data[n - 3] << 8 | data[n - 2] << 16 | (uint32_t)data[n - 1] << 24)) {
        fprintf(stderr, "bs2server: %s is damaged; its edits are left out\n", path);
        free(data);
        return;
    }
    netr_init(&r, data, (int)(n - 4));
    if (netr_u32(&r) != EDITS_MAGIC) {
        free(data);
        return;
    }
    chunks = netr_u32(&r);
    for (k = 0; k < chunks && !r.err; k++) {
        int32_t cx = netr_i32(&r), cz = netr_i32(&r);
        uint32_t m = netr_u32(&r), j;
        SrvChunk *c;

        if (r.err || m > NET_CELLS || floor_div(cx, SRV_REGION) != rx || floor_div(cz, SRV_REGION) != rz)
            break;
        c = slot_find(e, cx, cz, true);
        for (j = 0; j < m && !r.err && c; j++) {
            NetCellEdit ce;

            ce.cell = (uint16_t)netr_u16(&r);
            ce.block = (uint8_t)netr_u8(&r);
            ce.state = (uint8_t)netr_u8(&r);
            if (!r.err && ce.cell < NET_CELLS && block_id_ok(ce.block))
                put(e, c, &ce);
        }
    }
    free(data);
}

static bool region_save(SrvEdits *e, int rx, int rz)
{
    char path[300];
    long size = 12;
    uint32_t chunks = 0, crc;
    uint8_t *buf;
    NetW w;
    int i;
    bool ok;

    for (i = 0; i < e->cap; i++) {
        SrvChunk *c = &e->c[i];

        if (held(c) && c->n > 0 && floor_div(c->cx, SRV_REGION) == rx && floor_div(c->cz, SRV_REGION) == rz) {
            size += 12 + 4L * c->n;
            chunks++;
        }
    }
    buf = malloc((size_t)size);
    if (!buf)
        return false;
    netw_init(&w, buf, (int)size);
    netw_u32(&w, EDITS_MAGIC);
    netw_u32(&w, chunks);
    for (i = 0; i < e->cap; i++) {
        SrvChunk *c = &e->c[i];
        int j;

        if (!held(c) || c->n == 0 || floor_div(c->cx, SRV_REGION) != rx || floor_div(c->cz, SRV_REGION) != rz)
            continue;
        netw_i32(&w, c->cx);
        netw_i32(&w, c->cz);
        netw_u32(&w, (uint32_t)c->n);
        for (j = 0; j < c->n; j++) {
            netw_u16(&w, c->e[j].cell);
            netw_u8(&w, c->e[j].block);
            netw_u8(&w, c->e[j].state);
        }
    }
    crc = save_crc32(buf, (size_t)w.n);
    netw_u32(&w, crc);
    region_path(e, rx, rz, path, sizeof path);
    ok = !w.err && srv_write_file(path, buf, w.n);
    free(buf);
    return ok;
}

bool srv_edits_init(SrvEdits *e, const char *dir)
{
    memset(e, 0, sizeof *e);
    snprintf(e->dir, sizeof e->dir, "%s", dir);
    return srv_mkdir(dir);
}

void srv_edits_free(SrvEdits *e)
{
    int i;

    for (i = 0; i < e->cap; i++)
        free(e->c[i].e);
    free(e->c);
    free(e->regions);
    memset(e, 0, sizeof *e);
}

SrvChunk *srv_edits_find(SrvEdits *e, int32_t cx, int32_t cz, bool make)
{
    region_load(e, floor_div(cx, SRV_REGION), floor_div(cz, SRV_REGION));
    return slot_find(e, cx, cz, make);
}

bool srv_edits_put(SrvEdits *e, int x, int y, int z, int block, int state)
{
    int cx = block_to_chunk(x), cz = block_to_chunk(z);
    SrvChunk *c = srv_edits_find(e, cx, cz, true);
    NetCellEdit ce;

    if (!c || y < 0 || y >= 128)
        return false;
    ce.cell = (uint16_t)net_cell(block_to_local(x), y, block_to_local(z));
    ce.block = (uint8_t)block;
    ce.state = (uint8_t)state;
    c->dirty = true;
    return put(e, c, &ce);
}

void srv_edits_apply(SrvEdits *e, Chunk *ch, int cx, int cz)
{
    SrvChunk *c = srv_edits_find(e, cx, cz, false);
    int i;

    for (i = 0; c && i < c->n; i++) {
        int lx, y, lz;

        net_uncell(c->e[i].cell, &lx, &y, &lz);
        chunk_set(ch, lx, y, lz, c->e[i].block);
        chunk_state_set(ch, lx, y, lz, c->e[i].state);
    }
}

bool srv_edits_save(SrvEdits *e)
{
    int i, k;
    bool ok = true;

    for (k = 0; k < e->regions_n; k++) {
        int rx = e->regions[2 * k], rz = e->regions[2 * k + 1];
        bool dirty = false;

        for (i = 0; i < e->cap && !dirty; i++)
            dirty = held(&e->c[i]) && e->c[i].dirty && floor_div(e->c[i].cx, SRV_REGION) == rx &&
                    floor_div(e->c[i].cz, SRV_REGION) == rz;
        if (!dirty)
            continue;
        if (!region_save(e, rx, rz)) {
            ok = false;
            continue;
        }
        for (i = 0; i < e->cap; i++)
            if (held(&e->c[i]) && floor_div(e->c[i].cx, SRV_REGION) == rx &&
                floor_div(e->c[i].cz, SRV_REGION) == rz)
                e->c[i].dirty = false;
    }
    e->failed = !ok;
    return ok;
}
