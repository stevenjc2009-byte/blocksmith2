#include "save_map.h"

#include <stdlib.h>
#include <string.h>

#include "block.h"
#include "save_internal.h"
#include "save_io.h"
#include "world_coords.h"

/* map.dat's packing and reading (save_map.h, row 7-04). */

#define MAP_VERSION 1u

size_t save_map_size(const MapStore *ms)
{
    return SAVE_MAP_SIZE((size_t)ms->used);
}

size_t save_map_pack(const MapStore *ms, uint8_t *out)
{
    size_t size = save_map_size(ms);
    uint8_t *p = out + 12;
    int i;

    put32(out + 8, (uint32_t)ms->used);
    for (i = 0; i < ms->used; i++) {
        const MapChunk *m = &ms->chunk[i];

        put32(p, (uint32_t)m->cx);
        put32(p + 4, (uint32_t)m->cz);
        memcpy(p + 8, m->top, MAP_COLUMNS);
        memcpy(p + 8 + MAP_COLUMNS, m->height, MAP_COLUMNS);
        p += SAVE_MAP_CHUNK_BYTES;
    }
    seal_as(out, size, "BS2M", MAP_VERSION);
    return size;
}

/* Chunk k's bytes in a file. */
static const uint8_t *chunk_bytes(const uint8_t *in, uint32_t k)
{
    return in + 12 + k * SAVE_MAP_CHUNK_BYTES;
}

/* One chunk's bytes: a block for every top, a height inside the world. */
static bool chunk_ok(const uint8_t *p)
{
    int i;

    for (i = 0; i < MAP_COLUMNS; i++)
        if (!block_id_ok(p[8 + i]) || p[8 + MAP_COLUMNS + i] >= WORLD_HEIGHT) /* overnight 11-30: ids */
            return false;
    return true;
}

bool save_map_ok(const uint8_t *in, long n)
{
    uint32_t count, i, j;

    if (n < (long)SAVE_MAP_SIZE(0))
        return false;
    count = get32(in + 8);
    if (count > MAP_CHUNKS || n != (long)SAVE_MAP_SIZE(count) ||
        !sealed_as(in, (size_t)n, "BS2M", MAP_VERSION))
        return false;
    for (i = 0; i < count; i++) {
        if (!chunk_ok(chunk_bytes(in, i)))
            return false;
        for (j = 0; j < i; j++) /* each chunk once */
            if (memcmp(chunk_bytes(in, i), chunk_bytes(in, j), 8) == 0)
                return false;
    }
    return true;
}

bool save_map_unpack(const uint8_t *in, long n, MapStore *ms)
{
    uint32_t count, i;

    if (!save_map_ok(in, n))
        return false;
    mapstore_init(ms);
    count = get32(in + 8);
    for (i = 0; i < count; i++) {
        const uint8_t *p = chunk_bytes(in, i);
        MapChunk *m = &ms->chunk[i];

        m->cx = (int32_t)get32(p);
        m->cz = (int32_t)get32(p + 4);
        memcpy(m->top, p + 8, MAP_COLUMNS);
        memcpy(m->height, p + 8 + MAP_COLUMNS, MAP_COLUMNS);
    }
    ms->used = (int)count;
    return true;
}

static bool file_ok(const uint8_t *buf, long n, void *arg)
{
    (void)arg;
    return save_map_ok(buf, n);
}

bool save_map_read(const SaveWorld *sw, MapStore *ms)
{
    char path[SAVE_PATH_MAX];
    uint8_t *buf;
    long n;
    bool ok;

    mapstore_init(ms);
    buf = malloc(SAVE_MAP_MAX); /* one read a world, so no buffer kept */
    if (buf == NULL || !save_join(path, sw->dir, "map.dat")) {
        free(buf);
        return false;
    }
    n = save_read_file(path, buf, SAVE_MAP_MAX, file_ok, NULL);
    ok = n >= 0 && save_map_unpack(buf, n, ms);
    free(buf);
    return ok;
}

bool save_map_job_add(SaveJob *j, const MapStore *ms, const SaveWorld *sw)
{
    SaveJobFile *f;

    if (ms == NULL || sw == NULL)
        return true;
    if (j->n >= SAVE_JOB_FILES) {
        j->failed++;
        return false;
    }
    f = &j->file[j->n];
    memset(f, 0, sizeof *f);
    f->n = save_map_size(ms);
    if (!save_join(f->path, sw->dir, "map.dat") || (f->data = malloc(f->n)) == NULL) {
        j->failed++;
        return false;
    }
    save_map_pack(ms, f->data);
    j->n++;
    return true;
}
