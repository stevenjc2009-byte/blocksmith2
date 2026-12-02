#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "block.h"
#include "save.h"
#include "save_internal.h"
#include "save_map.h"
#include "test.h"

/* Row 7-04: map.dat: packing and reading, a world folder's file written by
 * a save job and read back, and every kind of bad file reading as an empty
 * map without stopping anything. */

#define ROOT "build-host/maptest"

static MapStore s_a, s_b;
static Chunk s_c;
static SaveWorld s_sw;
static SaveJob s_job;
static uint8_t s_buf[SAVE_MAP_MAX];

static void fill(MapStore *ms)
{
    int i, x;

    mapstore_init(ms);
    for (i = 0; i < 5; i++) {
        chunk_clear(&s_c);
        for (x = 0; x < CHUNK_SIZE; x++)
            chunk_set(&s_c, x, 10 + i, x, BLOCK_STONE + (i % 3));
        mapstore_record_chunk(ms, &s_c, i - 2, 3 * i);
    }
}

static int same(const MapStore *a, const MapStore *b)
{
    int i;

    if (a->used != b->used)
        return 0;
    for (i = 0; i < a->used; i++) {
        const MapChunk *m = mapstore_find(b, a->chunk[i].cx, a->chunk[i].cz);

        if (m == NULL || memcmp(m->top, a->chunk[i].top, MAP_COLUMNS) != 0 ||
            memcmp(m->height, a->chunk[i].height, MAP_COLUMNS) != 0)
            return 0;
    }
    return 1;
}

static void test_pack(void)
{
    size_t n;

    fill(&s_a);
    n = save_map_size(&s_a);
    CHECK_EQ_INT((int)n, 12 + 5 * (8 + 512) + 4 + 4); /* + the coarse count */
    CHECK_EQ_INT((int)save_map_pack(&s_a, s_buf), (int)n);
    CHECK_EQ_INT(memcmp(s_buf, "BS2M", 4), 0);
    CHECK_EQ_INT(save_map_ok(s_buf, (long)n), 1);
    CHECK_EQ_INT(save_map_unpack(s_buf, (long)n, &s_b), 1);
    CHECK_EQ_INT(same(&s_a, &s_b), 1);
    /* An empty map is a good file too. */
    mapstore_init(&s_a);
    n = save_map_pack(&s_a, s_buf);
    CHECK_EQ_INT(save_map_unpack(s_buf, (long)n, &s_b), 1);
    CHECK_EQ_INT(s_b.used, 0);
    /* The biggest map fits its buffer. */
    CHECK_EQ_INT((int)SAVE_MAP_SIZE(MAP_CHUNKS, MAP_FAR_CHUNKS) == (int)SAVE_MAP_MAX, 1);
}

static void test_bad(void)
{
    size_t n;

    fill(&s_a);
    n = save_map_pack(&s_a, s_buf);
    CHECK_EQ_INT(save_map_ok(s_buf, (long)n - 1), 0); /* short */
    CHECK_EQ_INT(save_map_ok(s_buf, 0), 0);
    CHECK_EQ_INT(save_map_ok(s_buf, 11), 0);
    s_buf[100] ^= 1; /* damaged: the CRC no longer fits */
    CHECK_EQ_INT(save_map_ok(s_buf, (long)n), 0);
    fill(&s_b);
    CHECK_EQ_INT(save_map_unpack(s_buf, (long)n, &s_b), 0);
    CHECK_EQ_INT(s_b.used, 5); /* untouched */
    save_map_pack(&s_a, s_buf);
    s_buf[4] ^= 0x7f; /* another version */
    CHECK_EQ_INT(save_map_ok(s_buf, (long)n), 0);
    save_map_pack(&s_a, s_buf);
    s_buf[0] = 'X'; /* another file */
    CHECK_EQ_INT(save_map_ok(s_buf, (long)n), 0);
    /* A count too big, then a block that is not one, a height off the top. */
    save_map_pack(&s_a, s_buf);
    s_buf[8] = 0xff;
    s_buf[9] = 0xff;
    CHECK_EQ_INT(save_map_ok(s_buf, (long)n), 0);
    save_map_pack(&s_a, s_buf);
    CHECK_EQ_INT(save_map_ok(s_buf, (long)n), 1);
    /* Re-sealed (so the CRC fits), a top that is no block, a height off the top. */
    s_buf[12 + 8 + 3] = (uint8_t)BLOCK_COUNT; /* blk-: no such block while BLOCK_COUNT < 256 */
    seal_as(s_buf, n, "BS2M", 2);
    CHECK_EQ_INT(save_map_ok(s_buf, (long)n), block_id_ok((uint8_t)BLOCK_COUNT));
    s_buf[12 + 8 + 3] = 1;
    s_buf[12 + 8 + MAP_COLUMNS + 3] = (uint8_t)WORLD_HEIGHT;
    seal_as(s_buf, n, "BS2M", 2);
    CHECK_EQ_INT(save_map_ok(s_buf, (long)n), 0);
    s_buf[12 + 8 + MAP_COLUMNS + 3] = 5;
    seal_as(s_buf, n, "BS2M", 2);
    CHECK_EQ_INT(save_map_ok(s_buf, (long)n), 1); /* back to good: the sealing is right */
    /* The same chunk twice. */
    memcpy(s_buf + 12 + SAVE_MAP_CHUNK_BYTES, s_buf + 12, 8);
    seal_as(s_buf, n, "BS2M", 2);
    CHECK_EQ_INT(save_map_ok(s_buf, (long)n), 0);
}

static void wipe_file(const char *name)
{
    char path[SAVE_PATH_MAX + 16];

    snprintf(path, sizeof path, "%s/%s", s_sw.dir, name);
    remove(path);
}

static void test_files(void)
{
    char path[SAVE_PATH_MAX + 16];
    FILE *f;
    long n;

    CHECK_EQ_INT(save_root_make(ROOT), 1);
    CHECK_EQ_INT(save_world_open(&s_sw, ROOT, 1, true), 1);
    wipe_file("map.dat");
    /* No file: an empty map, and the read says so. */
    fill(&s_b);
    CHECK_EQ_INT(save_map_read(&s_sw, &s_b), 0);
    CHECK_EQ_INT(s_b.used, 0);
    /* A job adds it, the job writes it, the read brings it back. */
    fill(&s_a);
    memset(&s_job, 0, sizeof s_job);
    CHECK_EQ_INT(save_map_job_add(&s_job, &s_a, &s_sw), 1);
    CHECK_EQ_INT(s_job.n, 1);
    CHECK_EQ_INT(save_job_run(&s_job), 1);
    CHECK_EQ_INT(save_job_end(&s_job, NULL), 1);
    CHECK_EQ_INT(save_map_read(&s_sw, &s_b), 1);
    CHECK_EQ_INT(same(&s_a, &s_b), 1);
    /* A damaged file on disk: empty map, nothing else. */
    snprintf(path, sizeof path, "%s/map.dat", s_sw.dir);
    f = fopen(path, "r+b");
    CHECK_EQ_INT(f != NULL, 1);
    if (f != NULL) {
        fseek(f, 200, SEEK_SET);
        fputc(0x55, f);
        fputc(0xaa, f);
        fclose(f);
    }
    fill(&s_b);
    CHECK_EQ_INT(save_map_read(&s_sw, &s_b), 0);
    CHECK_EQ_INT(s_b.used, 0);
    /* A short file, then an empty one, then garbage. */
    f = fopen(path, "wb");
    if (f != NULL) {
        fwrite("BS2M", 1, 4, f);
        fclose(f);
    }
    fill(&s_b);
    CHECK_EQ_INT(save_map_read(&s_sw, &s_b), 0);
    CHECK_EQ_INT(s_b.used, 0);
    f = fopen(path, "wb");
    if (f != NULL)
        fclose(f);
    CHECK_EQ_INT(save_map_read(&s_sw, &s_b), 0);
    f = fopen(path, "wb");
    if (f != NULL) {
        for (n = 0; n < 5000; n++)
            fputc((int)(n * 7 + 3) & 0xff, f);
        fclose(f);
    }
    fill(&s_b);
    CHECK_EQ_INT(save_map_read(&s_sw, &s_b), 0);
    CHECK_EQ_INT(s_b.used, 0);
    /* A wrong-version file (a good one with its version changed). */
    fill(&s_a);
    n = (long)save_map_pack(&s_a, s_buf);
    s_buf[4] += 1;
    f = fopen(path, "wb");
    if (f != NULL) {
        fwrite(s_buf, 1, (size_t)n, f);
        fclose(f);
    }
    CHECK_EQ_INT(save_map_read(&s_sw, &s_b), 0);
    CHECK_EQ_INT(s_b.used, 0);
    /* No store or no folder: the job adds nothing and does not fail. */
    memset(&s_job, 0, sizeof s_job);
    CHECK_EQ_INT(save_map_job_add(&s_job, NULL, &s_sw), 1);
    CHECK_EQ_INT(save_map_job_add(&s_job, &s_a, NULL), 1);
    CHECK_EQ_INT(s_job.n, 0);
    /* A full job counts a failure and adds nothing. */
    s_job.n = SAVE_JOB_FILES;
    CHECK_EQ_INT(save_map_job_add(&s_job, &s_a, &s_sw), 0);
    CHECK_EQ_INT(s_job.failed, 1);
    save_world_close(&s_sw);
    wipe_file("map.dat");
}

void test_save_map(void)
{
    test_pack();
    test_bad();
    test_files();
}
