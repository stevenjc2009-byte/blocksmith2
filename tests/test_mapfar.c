#include <stdlib.h>
#include <string.h>

#include "block.h"
#include "mapstore.h"
#include "save_internal.h"
#include "save_map.h"
#include "test.h"

/* BUG-5: the map store keeps a chunk coarse (4 x 4 samples) when the full
 * tier is full, instead of forgetting it; map.dat version 2 saves both
 * tiers, version 1 still reads, and a file with a chunk twice is refused. */

static MapStore s_ms, s_b;
static Chunk s_c;

/* Chunk s_c: column (x, z) is stone or dirt by (x / 4) % 2 and 20 + z tall,
 * so each coarse sample (the column at 4s + 2) has its own answer. */
static void pattern(void)
{
    int x, y, z;

    chunk_clear(&s_c);
    for (z = 0; z < CHUNK_SIZE; z++)
        for (x = 0; x < CHUNK_SIZE; x++)
            for (y = 0; y <= 20 + z; y++)
                chunk_set(&s_c, x, y, z, (x / 4) % 2 ? BLOCK_DIRT : BLOCK_STONE);
}

static void flat(void)
{
    int x, z;

    chunk_clear(&s_c);
    for (z = 0; z < CHUNK_SIZE; z++)
        for (x = 0; x < CHUNK_SIZE; x++)
            chunk_set(&s_c, x, 10, z, BLOCK_STONE);
}

/* Every stored chunk of both tiers is found by its position, as itself. */
static int chains_ok(const MapStore *ms)
{
    int i;

    for (i = 0; i < ms->used; i++)
        if (mapstore_find(ms, ms->chunk[i].cx, ms->chunk[i].cz) != &ms->chunk[i] ||
            mapstore_find_far(ms, ms->chunk[i].cx, ms->chunk[i].cz) != NULL)
            return 0;
    for (i = 0; i < ms->far_used; i++)
        if (mapstore_find_far(ms, ms->far[i].cx, ms->far[i].cz) != &ms->far[i])
            return 0;
    return 1;
}

static void test_demote(void)
{
    int i, x, z, top, h, bad = 0;

    mapstore_init(&s_ms);
    mapstore_center(&s_ms, 0, 0);
    flat();
    for (i = 0; i < MAP_CHUNKS - 1; i++)
        mapstore_record_chunk(&s_ms, &s_c, i, 0);
    pattern();
    mapstore_record_chunk(&s_ms, &s_c, MAP_CHUNKS - 1, 0); /* the farthest */
    CHECK_EQ_INT(s_ms.used, MAP_CHUNKS);
    CHECK_EQ_INT(s_ms.far_used, 0);
    flat();
    mapstore_record_chunk(&s_ms, &s_c, -1, 0); /* full: the farthest, the pattern, goes coarse */
    CHECK_EQ_INT(s_ms.used, MAP_CHUNKS);
    CHECK_EQ_INT(s_ms.far_used, 1);
    CHECK_EQ_INT(mapstore_find(&s_ms, MAP_CHUNKS - 1, 0) == NULL, 1);
    CHECK_EQ_INT(mapstore_find_far(&s_ms, MAP_CHUNKS - 1, 0) != NULL, 1);
    CHECK_EQ_INT(mapstore_find_far(&s_ms, 0, 0) == NULL, 1); /* a full one has no coarse copy */
    for (z = 0; z < CHUNK_SIZE; z++)
        for (x = 0; x < CHUNK_SIZE; x++) {
            int sz = z / 4 * 4 + 2;

            if (!mapstore_column(&s_ms, (MAP_CHUNKS - 1) * CHUNK_SIZE + x, z, &top, &h) ||
                h != 20 + sz || top != ((x / 4) % 2 ? BLOCK_DIRT : BLOCK_STONE))
                bad++;
        }
    CHECK_EQ_INT(bad, 0); /* the sample standing for each column, both ways */
    CHECK_EQ_INT(mapstore_column(&s_ms, 5000 * CHUNK_SIZE, 0, &top, &h), 0); /* never seen */
    CHECK_EQ_INT(chains_ok(&s_ms), 1);
    /* Seen again in full: the coarse copy goes, and the farthest full one takes its turn. */
    pattern();
    mapstore_record_chunk(&s_ms, &s_c, MAP_CHUNKS - 1, 0);
    CHECK_EQ_INT(mapstore_find(&s_ms, MAP_CHUNKS - 1, 0) != NULL, 1);
    CHECK_EQ_INT(mapstore_find_far(&s_ms, MAP_CHUNKS - 1, 0) == NULL, 1);
    CHECK_EQ_INT(s_ms.far_used, 1);
    CHECK_EQ_INT(mapstore_find_far(&s_ms, MAP_CHUNKS - 2, 0) != NULL, 1);
    CHECK_EQ_INT(chains_ok(&s_ms), 1);
}

static void test_far_full(void)
{
    uint8_t t[MAP_FAR_COLUMNS] = {0}, hh[MAP_FAR_COLUMNS] = {0};
    int i;

    mapstore_init(&s_ms);
    mapstore_center(&s_ms, 0, 0);
    flat();
    for (i = 0; i < MAP_CHUNKS + MAP_FAR_CHUNKS + 100; i++)
        mapstore_record_chunk(&s_ms, &s_c, i, 0);
    CHECK_EQ_INT(s_ms.used, MAP_CHUNKS);
    CHECK_EQ_INT(s_ms.far_used, MAP_FAR_CHUNKS); /* coarse is full: the farthest goes, no more is kept */
    CHECK_EQ_INT(mapstore_find_far(&s_ms, MAP_CHUNKS - 1, 0) != NULL, 1); /* the nearest coarse stays (the first demoted) */
    CHECK_EQ_INT(mapstore_find_far(&s_ms, MAP_CHUNKS, 0) != NULL, 1); /* the nearest coarse stays */
    CHECK_EQ_INT(mapstore_find_far(&s_ms, MAP_CHUNKS + MAP_FAR_CHUNKS + 50, 0) == NULL, 1);
    CHECK_EQ_INT(chains_ok(&s_ms), 1);
    /* A coarse chunk is not loaded where a full one is. */
    CHECK_EQ_INT(mapstore_load_far(&s_ms, 3, 0, t, hh), 0);
    /* The store stays about as small as before: 532 KB then, about the same now. */
    CHECK_EQ_INT(sizeof(MapStore) <= 540000, 1);
    /* ... and holds several times the chunks it did (1024). */
    CHECK_EQ_INT(MAP_CHUNKS + MAP_FAR_CHUNKS >= 3 * 1024, 1);
}

static void test_v2(void)
{
    uint8_t *buf = malloc(SAVE_MAP_MAX);
    uint8_t *far;
    size_t n;
    int i, bad = 0;

    CHECK_EQ_INT(buf != NULL, 1);
    if (buf == NULL)
        return;
    mapstore_init(&s_ms);
    mapstore_center(&s_ms, 0, 0);
    flat();
    for (i = 0; i < MAP_CHUNKS + 60; i++)
        mapstore_record_chunk(&s_ms, &s_c, i, 0);
    n = save_map_size(&s_ms);
    CHECK_EQ_INT((long)n, (long)SAVE_MAP_SIZE(MAP_CHUNKS, 60));
    CHECK_EQ_INT((long)save_map_pack(&s_ms, buf), (long)n);
    CHECK_EQ_INT((int)get32(buf + 4), 2);
    CHECK_EQ_INT(save_map_ok(buf, (long)n), 1);
    CHECK_EQ_INT(save_map_unpack(buf, (long)n, &s_b), 1);
    CHECK_EQ_INT(s_b.used, MAP_CHUNKS);
    CHECK_EQ_INT(s_b.far_used, 60);
    for (i = 0; i < s_ms.far_used; i++) {
        const MapFar *f = mapstore_find_far(&s_b, s_ms.far[i].cx, s_ms.far[i].cz);

        if (f == NULL || memcmp(f->top, s_ms.far[i].top, MAP_FAR_COLUMNS) != 0 ||
            memcmp(f->height, s_ms.far[i].height, MAP_FAR_COLUMNS) != 0)
            bad++;
    }
    CHECK_EQ_INT(bad, 0);
    CHECK_EQ_INT(chains_ok(&s_b), 1);
    /* The same chunk once full and once coarse: refused (between the tiers). */
    far = buf + 12 + (size_t)MAP_CHUNKS * SAVE_MAP_CHUNK_BYTES + 4;
    memcpy(far, buf + 12, 8);
    seal_as(buf, n, "BS2M", 2);
    CHECK_EQ_INT(save_map_ok(buf, (long)n), 0);
    save_map_pack(&s_ms, buf);
    memcpy(far, far + SAVE_MAP_FAR_BYTES, 8); /* coarse chunk 0 = coarse chunk 1 */
    seal_as(buf, n, "BS2M", 2);
    CHECK_EQ_INT(save_map_ok(buf, (long)n), 0);
    /* A coarse count that does not fit the size: refused. */
    save_map_pack(&s_ms, buf);
    put32(buf + 12 + (size_t)MAP_CHUNKS * SAVE_MAP_CHUNK_BYTES, 61);
    seal_as(buf, n, "BS2M", 2);
    CHECK_EQ_INT(save_map_ok(buf, (long)n), 0);
    free(buf);
}

/* A version 1 file of count chunks (cx = i, cz = 0), as the game wrote it. */
static size_t v1_file(uint8_t *buf, uint32_t count)
{
    size_t n = SAVE_MAP_V1_SIZE(count);
    uint32_t i;

    memset(buf, 0, n);
    put32(buf + 8, count);
    for (i = 0; i < count; i++) {
        uint8_t *p = buf + 12 + (size_t)i * SAVE_MAP_CHUNK_BYTES;

        put32(p, i);
        memset(p + 8, BLOCK_STONE, MAP_COLUMNS);
        memset(p + 8 + MAP_COLUMNS, 7, MAP_COLUMNS);
    }
    seal_as(buf, n, "BS2M", 1);
    return n;
}

static void test_v1(void)
{
    uint8_t *buf = malloc(SAVE_MAP_V1_SIZE(1100));
    int i, seen = 0, top, h;
    size_t n;

    CHECK_EQ_INT(buf != NULL, 1);
    if (buf == NULL)
        return;
    n = v1_file(buf, 1000); /* more than the 768 the full tier holds */
    CHECK_EQ_INT(save_map_ok(buf, (long)n), 1);
    CHECK_EQ_INT(save_map_unpack(buf, (long)n, &s_b), 1);
    CHECK_EQ_INT(s_b.used, MAP_CHUNKS);
    CHECK_EQ_INT(s_b.far_used, 1000 - MAP_CHUNKS);
    for (i = 0; i < 1000; i++)
        if (mapstore_column(&s_b, i * CHUNK_SIZE + 9, 9, &top, &h) && top == BLOCK_STONE && h == 7)
            seen++;
    CHECK_EQ_INT(seen, 1000); /* nothing lost on the way in */
    CHECK_EQ_INT(chains_ok(&s_b), 1);
    n = v1_file(buf, 1025); /* more than any version 1 file held */
    CHECK_EQ_INT(save_map_ok(buf, (long)n), 0);
    n = v1_file(buf, 1024);
    CHECK_EQ_INT(save_map_ok(buf, (long)n), 1);
    memcpy(buf + 12 + SAVE_MAP_CHUNK_BYTES * 1000, buf + 12, 8); /* a chunk twice, far apart in the file */
    seal_as(buf, n, "BS2M", 1);
    CHECK_EQ_INT(save_map_ok(buf, (long)n), 0);
    free(buf);
}

void test_mapfar(void)
{
    test_demote();
    test_far_full();
    test_v2();
    test_v1();
}
