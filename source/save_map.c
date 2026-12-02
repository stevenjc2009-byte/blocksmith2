#include "save_map.h"

#include <stdlib.h>
#include <string.h>

#include "block.h"
#include "save_internal.h"
#include "save_io.h"
#include "world_coords.h"

/* map.dat's packing and reading (save_map.h, row 7-04). */

#define MAP_VERSION 2u /* 1: full chunks only (up to 1024), read still */
#define MAP_VERSION_1 1u
#define MAP_V1_MAX SAVE_MAP_V1_MAX

size_t save_map_size(const MapStore *ms)
{
    return SAVE_MAP_SIZE((size_t)ms->used, (size_t)ms->far_used);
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
    put32(p, (uint32_t)ms->far_used);
    p += 4;
    for (i = 0; i < ms->far_used; i++) {
        const MapFar *f = &ms->far[i];

        put32(p, (uint32_t)f->cx);
        put32(p + 4, (uint32_t)f->cz);
        memcpy(p + 8, f->top, MAP_FAR_COLUMNS);
        memcpy(p + 8 + MAP_FAR_COLUMNS, f->height, MAP_FAR_COLUMNS);
        p += SAVE_MAP_FAR_BYTES;
    }
    seal_as(out, size, "BS2M", MAP_VERSION);
    return size;
}

/* Chunk k's bytes in a file. */
static const uint8_t *chunk_bytes(const uint8_t *in, uint32_t k)
{
    return in + 12 + k * SAVE_MAP_CHUNK_BYTES;
}

/* One record's bytes (cols tops then cols heights after the 8 of position):
 * a block for every top, a height inside the world. */
static bool cols_ok(const uint8_t *p, int cols)
{
    int i;

    for (i = 0; i < cols; i++)
        if (!block_id_ok(p[8 + i]) || p[8 + cols + i] >= WORLD_HEIGHT) /* overnight 11-30: ids */
            return false;
    return true;
}

static int key_cmp(const void *a, const void *b)
{
    uint64_t x = *(const uint64_t *)a, y = *(const uint64_t *)b;

    return x < y ? -1 : x > y;
}

static uint64_t key_of(const uint8_t *p)
{
    return (uint64_t)get32(p) << 32 | get32(p + 4);
}

/* No position in the nf full chunks at in+12 and the nr coarse ones at far
 * twice (between the two kinds too). Sorted, so n log n, not n squared;
 * false if there is no room to sort in. */
static bool all_different(const uint8_t *in, uint32_t nf, const uint8_t *far, uint32_t nr)
{
    uint64_t *key = malloc(((size_t)nf + nr + 1) * sizeof *key);
    uint32_t i;
    bool ok = key != NULL;

    for (i = 0; ok && i < nf; i++)
        key[i] = key_of(chunk_bytes(in, i));
    for (i = 0; ok && i < nr; i++)
        key[nf + i] = key_of(far + i * SAVE_MAP_FAR_BYTES);
    if (ok) {
        qsort(key, (size_t)nf + nr, sizeof *key, key_cmp);
        for (i = 1; i < nf + nr; i++)
            if (key[i] == key[i - 1])
                ok = false;
    }
    free(key);
    return ok;
}

/* Where a good file's coarse part starts (0 for version 1) and how many
 * of each kind it holds; false if it is not a map.dat the game takes. */
static bool layout(const uint8_t *in, long n, uint32_t *nf, uint32_t *nr, const uint8_t **far)
{
    uint32_t version;

    *nf = 0;
    *nr = 0;
    *far = NULL;
    if (n < (long)SAVE_MAP_V1_SIZE(0))
        return false;
    *nf = get32(in + 8);
    version = get32(in + 4);
    if (version == MAP_VERSION_1)
        return *nf <= MAP_V1_MAX && n == (long)SAVE_MAP_V1_SIZE(*nf) &&
               sealed_as(in, (size_t)n, "BS2M", MAP_VERSION_1);
    if (*nf > MAP_CHUNKS || n < (long)SAVE_MAP_SIZE(*nf, 0))
        return false;
    *nr = get32(chunk_bytes(in, *nf));
    *far = chunk_bytes(in, *nf) + 4;
    return *nr <= MAP_FAR_CHUNKS && n == (long)SAVE_MAP_SIZE(*nf, *nr) &&
           sealed_as(in, (size_t)n, "BS2M", MAP_VERSION);
}

bool save_map_ok(const uint8_t *in, long n)
{
    uint32_t nf, nr, i;
    const uint8_t *far;

    if (!layout(in, n, &nf, &nr, &far))
        return false;
    for (i = 0; i < nf; i++)
        if (!cols_ok(chunk_bytes(in, i), MAP_COLUMNS))
            return false;
    for (i = 0; i < nr; i++)
        if (!cols_ok(far + i * SAVE_MAP_FAR_BYTES, MAP_FAR_COLUMNS))
            return false;
    return all_different(in, nf, far, nr); /* each chunk once */
}

bool save_map_unpack(const uint8_t *in, long n, MapStore *ms)
{
    uint32_t nf, nr, i;
    const uint8_t *far;

    if (!save_map_ok(in, n))
        return false;
    layout(in, n, &nf, &nr, &far);
    mapstore_init(ms);
    for (i = 0; i < nf; i++) { /* a version 1 file past MAP_CHUNKS spills into the coarse tier */
        const uint8_t *p = chunk_bytes(in, i);

        mapstore_load_chunk(ms, (int32_t)get32(p), (int32_t)get32(p + 4), p + 8, p + 8 + MAP_COLUMNS);
    }
    for (i = 0; i < nr; i++) {
        const uint8_t *p = far + i * SAVE_MAP_FAR_BYTES;

        mapstore_load_far(ms, (int32_t)get32(p), (int32_t)get32(p + 4), p + 8, p + 8 + MAP_FAR_COLUMNS);
    }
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
    buf = malloc(SAVE_MAP_FILE_MAX); /* one read a world, so no buffer kept */
    if (buf == NULL || !save_join(path, sw->dir, "map.dat")) {
        free(buf);
        return false;
    }
    n = save_read_file(path, buf, SAVE_MAP_FILE_MAX, file_ok, NULL);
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
