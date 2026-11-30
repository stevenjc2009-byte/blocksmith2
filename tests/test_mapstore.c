#include <string.h>

#include "block.h"
#include "mapstore.h"
#include "test.h"
#include "world.h"

/* Row 7-04: the map store: recording a chunk, looking a column up, the top
 * block scan, a block change, dropping the farthest chunk, and the world
 * calling it on a chunk load and a block change. */

static MapStore s_ms;
static Chunk s_c;
static World s_w;

/* Chunk s_c: stone up to y 10 everywhere, and a column (3, 5) of dirt to 20. */
static void fill_chunk(void)
{
    int x, y, z;

    chunk_clear(&s_c);
    for (z = 0; z < CHUNK_SIZE; z++)
        for (x = 0; x < CHUNK_SIZE; x++)
            for (y = 0; y <= 10; y++)
                chunk_set(&s_c, x, y, z, BLOCK_STONE);
    for (y = 11; y <= 20; y++)
        chunk_set(&s_c, 3, y, 5, BLOCK_DIRT);
}

static void test_record(void)
{
    int top = -1, h = -1;

    mapstore_init(&s_ms);
    CHECK_EQ_INT(s_ms.used, 0);
    CHECK_EQ_INT(mapstore_find(&s_ms, 0, 0) == NULL, 1);
    CHECK_EQ_INT(mapstore_column(&s_ms, 0, 0, &top, &h), 0);
    fill_chunk();
    mapstore_record_chunk(&s_ms, &s_c, -1, 2); /* world x -16..-1, z 32..47 */
    CHECK_EQ_INT(s_ms.used, 1);
    CHECK_EQ_INT(mapstore_find(&s_ms, -1, 2) != NULL, 1);
    CHECK_EQ_INT(mapstore_find(&s_ms, 2, -1) == NULL, 1);
    CHECK_EQ_INT(mapstore_column(&s_ms, -16, 32, &top, &h), 1);
    CHECK_EQ_INT(top, BLOCK_STONE);
    CHECK_EQ_INT(h, 10);
    /* Local (3, 5) is world (-13, 37): the dirt column's top. */
    CHECK_EQ_INT(mapstore_column(&s_ms, -13, 37, &top, &h), 1);
    CHECK_EQ_INT(top, BLOCK_DIRT);
    CHECK_EQ_INT(h, 20);
    CHECK_EQ_INT(mapstore_column(&s_ms, 0, 0, &top, &h), 0); /* another chunk: unseen */
    /* Recording it again does not store a second copy. */
    mapstore_record_chunk(&s_ms, &s_c, -1, 2);
    CHECK_EQ_INT(s_ms.used, 1);
    /* An all-air column reads as air at height 0. */
    chunk_clear(&s_c);
    mapstore_record_chunk(&s_ms, &s_c, 4, 4);
    CHECK_EQ_INT(mapstore_column(&s_ms, 64, 64, &top, &h), 1);
    CHECK_EQ_INT(top, BLOCK_AIR);
    CHECK_EQ_INT(h, 0);
    /* The top is the first block down from the sky: a floating block counts. */
    chunk_set(&s_c, 7, 99, 8, BLOCK_SAND);
    chunk_set(&s_c, 7, 30, 8, BLOCK_STONE);
    mapstore_record_chunk(&s_ms, &s_c, 4, 4);
    CHECK_EQ_INT(mapstore_column(&s_ms, 64 + 7, 64 + 8, &top, &h), 1);
    CHECK_EQ_INT(top, BLOCK_SAND);
    CHECK_EQ_INT(h, 99);
}

static void test_set_column(void)
{
    int top, h;

    mapstore_init(&s_ms);
    fill_chunk();
    mapstore_record_chunk(&s_ms, &s_c, 0, 0);
    /* A block placed above the top: it is the new top. */
    chunk_set(&s_c, 1, 40, 1, BLOCK_SNOW);
    mapstore_set_column(&s_ms, &s_c, 0, 0, 1, 40, 1);
    mapstore_column(&s_ms, 1, 1, &top, &h);
    CHECK_EQ_INT(top, BLOCK_SNOW);
    CHECK_EQ_INT(h, 40);
    /* Taken away again: the column falls back to what was under it. */
    chunk_set(&s_c, 1, 40, 1, BLOCK_AIR);
    mapstore_set_column(&s_ms, &s_c, 0, 0, 1, 40, 1);
    mapstore_column(&s_ms, 1, 1, &top, &h);
    CHECK_EQ_INT(top, BLOCK_STONE);
    CHECK_EQ_INT(h, 10);
    /* A change under the top leaves it alone. */
    chunk_set(&s_c, 1, 4, 1, BLOCK_DIRT);
    mapstore_set_column(&s_ms, &s_c, 0, 0, 1, 4, 1);
    mapstore_column(&s_ms, 1, 1, &top, &h);
    CHECK_EQ_INT(top, BLOCK_STONE);
    CHECK_EQ_INT(h, 10);
    /* A neighbouring column is not touched. */
    mapstore_column(&s_ms, 2, 1, &top, &h);
    CHECK_EQ_INT(h, 10);
    /* A change in a chunk not stored: the whole chunk is recorded. */
    CHECK_EQ_INT(mapstore_find(&s_ms, 5, 5) == NULL, 1);
    mapstore_set_column(&s_ms, &s_c, 5, 5, 2, 2, 2);
    CHECK_EQ_INT(mapstore_find(&s_ms, 5, 5) != NULL, 1);
    CHECK_EQ_INT(s_ms.used, 2);
}

static void test_evict(void)
{
    int i, top, h;

    mapstore_init(&s_ms);
    fill_chunk();
    mapstore_center(&s_ms, 0, 0);
    for (i = 0; i < MAP_CHUNKS; i++)
        mapstore_record_chunk(&s_ms, &s_c, i, 0);
    CHECK_EQ_INT(s_ms.used, MAP_CHUNKS);
    CHECK_EQ_INT(mapstore_find(&s_ms, MAP_CHUNKS - 1, 0) != NULL, 1);
    /* Full: a new chunk takes the farthest one's place. */
    mapstore_record_chunk(&s_ms, &s_c, -3, 1);
    CHECK_EQ_INT(s_ms.used, MAP_CHUNKS);
    CHECK_EQ_INT(mapstore_find(&s_ms, -3, 1) != NULL, 1);
    CHECK_EQ_INT(mapstore_find(&s_ms, MAP_CHUNKS - 1, 0) == NULL, 1);
    CHECK_EQ_INT(mapstore_find(&s_ms, MAP_CHUNKS - 2, 0) != NULL, 1);
    CHECK_EQ_INT(mapstore_find(&s_ms, 0, 0) != NULL, 1);
    /* The player moves far east: now the chunks nearest the old centre go. */
    mapstore_center(&s_ms, 2000, 0);
    mapstore_record_chunk(&s_ms, &s_c, 2000, 0);
    CHECK_EQ_INT(mapstore_find(&s_ms, 2000, 0) != NULL, 1);
    CHECK_EQ_INT(mapstore_find(&s_ms, -3, 1) == NULL, 1); /* the farthest from 2000 */
    CHECK_EQ_INT(mapstore_find(&s_ms, MAP_CHUNKS - 2, 0) != NULL, 1);
    CHECK_EQ_INT(mapstore_column(&s_ms, 2000 * 16, 0, &top, &h), 1);
    CHECK_EQ_INT(h, 10);
}

/* The world's own hooks: a chunk load and a block change record. */
static void test_world_hooks(void)
{
    int x, z, y, top = 0, h = 0, want_top, want_h;

    mapstore_init(&s_ms);
    world_init(&s_w, 2026);
    world_set_map(&s_w, &s_ms);
    CHECK_EQ_INT(s_ms.used, 0);
    world_load(&s_w, 0, 0);
    CHECK_EQ_INT(s_ms.used, 1);
    CHECK_EQ_INT(mapstore_find(&s_ms, 0, 0) != NULL, 1);
    for (z = 0; z < CHUNK_SIZE; z += 5)
        for (x = 0; x < CHUNK_SIZE; x += 5) {
            want_top = BLOCK_AIR;
            want_h = 0;
            for (y = WORLD_HEIGHT - 1; y >= 0; y--)
                if (world_get(&s_w, x, y, z) != BLOCK_AIR) {
                    want_top = world_get(&s_w, x, y, z);
                    want_h = y;
                    break;
                }
            CHECK_EQ_INT(mapstore_column(&s_ms, x, z, &top, &h), 1);
            CHECK_EQ_INT(top, want_top);
            CHECK_EQ_INT(h, want_h);
        }
    /* A block set above the ground shows on the map; taken away, it goes. */
    world_set(&s_w, 4, WORLD_HEIGHT - 5, 4, BLOCK_SNOW);
    mapstore_column(&s_ms, 4, 4, &top, &h);
    CHECK_EQ_INT(top, BLOCK_SNOW);
    CHECK_EQ_INT(h, WORLD_HEIGHT - 5);
    world_set(&s_w, 4, WORLD_HEIGHT - 5, 4, BLOCK_AIR);
    mapstore_column(&s_ms, 4, 4, &top, &h);
    CHECK_EQ_INT(h < WORLD_HEIGHT - 5, 1);
    /* No store given: the world works as it did. */
    world_set_map(&s_w, NULL);
    world_load(&s_w, 1, 0);
    CHECK_EQ_INT(s_ms.used, 1);
}

void test_mapstore(void)
{
    test_record();
    test_set_column();
    test_evict();
    test_world_hooks();
}
