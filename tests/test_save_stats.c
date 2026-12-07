#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "save.h"
#include "save_internal.h"
#include "save_stats.h"
#include "test.h"

/* Row 7-06: stats.dat: its bytes in order, a world folder's file written
 * by a save job and read back, and every kind of bad file reading as all 0
 * without stopping anything. */

#define ROOT "build-host/statstest"

static SaveWorld s_sw;
static SaveJob s_job;
static uint8_t s_buf[SAVE_STATS_SIZE];

/* Each stat a different number, the last at the top. */
static void fill(Stats *st)
{
    int i;

    stats_init(st);
    for (i = 0; i < STATS_COUNT; i++)
        st->n[i] = 1000u * (uint32_t)i + 7u;
    st->n[STATS_DEATHS] = UINT32_MAX;
}

static int all_zero(const Stats *st)
{
    int i;

    for (i = 0; i < STATS_COUNT; i++)
        if (st->n[i] != 0)
            return 0;
    return 1;
}

static int same(const Stats *a, const Stats *b)
{
    return memcmp(a->n, b->n, sizeof a->n) == 0;
}

static void test_pack(void)
{
    Stats a, b;
    int i;

    CHECK_EQ_INT(SAVE_STATS_SIZE, 88); /* mark, version, count, 18 stats, CRC */
    CHECK_EQ_INT(SAVE_STATS_SIZE_V1, 56); /* the first ten-stat file */
    fill(&a);
    save_stats_pack(&a, s_buf);
    CHECK_EQ_INT(memcmp(s_buf, "BS2T", 4), 0);
    CHECK_EQ_INT((int)get32(s_buf + 4), 1);
    CHECK_EQ_INT((int)get32(s_buf + 8), STATS_COUNT);
    /* Each in stats.h's order, low byte first. */
    for (i = 0; i < STATS_COUNT; i++)
        CHECK_EQ_INT(get32(s_buf + 12 + 4 * i) == a.n[i], 1);
    CHECK_EQ_INT(s_buf[12 + 4 * STATS_WALKED], 0xef); /* 1007 = 0x3ef */
    CHECK_EQ_INT(s_buf[12 + 4 * STATS_WALKED + 1], 0x03);
    CHECK_EQ_INT(s_buf[12 + 4 * STATS_TIME], 7);
    CHECK_EQ_INT(s_buf[12 + 4 * STATS_DEATHS + 3], 0xff);
    CHECK_EQ_INT(sealed_as(s_buf, SAVE_STATS_SIZE, "BS2T", 1), 1);
    CHECK_EQ_INT(save_stats_ok(s_buf, SAVE_STATS_SIZE), 1);
    /* Back again, the part-way left at 0. */
    b.secs = b.walk = b.ride = 9.0f;
    b.placed = true;
    CHECK_EQ_INT(save_stats_unpack(s_buf, SAVE_STATS_SIZE, &b), 1);
    CHECK_EQ_INT(same(&a, &b), 1);
    CHECK_EQ_INT(b.secs == 0.0f && b.walk == 0.0f && b.ride == 0.0f && !b.placed, 1);
}

static void test_bad(void)
{
    Stats a, b;

    fill(&a);
    save_stats_pack(&a, s_buf);
    CHECK_EQ_INT(save_stats_ok(s_buf, SAVE_STATS_SIZE - 1), 0); /* short */
    CHECK_EQ_INT(save_stats_ok(s_buf, SAVE_STATS_SIZE + 1), 0); /* long */
    CHECK_EQ_INT(save_stats_ok(s_buf, 0), 0);
    s_buf[20] ^= 1; /* damaged */
    CHECK_EQ_INT(save_stats_ok(s_buf, SAVE_STATS_SIZE), 0);
    fill(&b);
    CHECK_EQ_INT(save_stats_unpack(s_buf, SAVE_STATS_SIZE, &b), 0);
    CHECK_EQ_INT(all_zero(&b), 1); /* a bad file is all 0 */
    save_stats_pack(&a, s_buf);
    s_buf[0] = 'X'; /* another file */
    CHECK_EQ_INT(save_stats_ok(s_buf, SAVE_STATS_SIZE), 0);
    save_stats_pack(&a, s_buf);
    seal_as(s_buf, SAVE_STATS_SIZE, "BS2M", 1); /* another file's mark, sealed */
    CHECK_EQ_INT(save_stats_ok(s_buf, SAVE_STATS_SIZE), 0);
    save_stats_pack(&a, s_buf);
    seal_as(s_buf, SAVE_STATS_SIZE, "BS2T", 2); /* another version, sealed */
    CHECK_EQ_INT(save_stats_ok(s_buf, SAVE_STATS_SIZE), 0);
    save_stats_pack(&a, s_buf);
    put32(s_buf + 8, STATS_COUNT + 1); /* another count, sealed */
    seal_as(s_buf, SAVE_STATS_SIZE, "BS2T", 1);
    CHECK_EQ_INT(save_stats_ok(s_buf, SAVE_STATS_SIZE), 0);
    put32(s_buf + 8, STATS_COUNT);
    seal_as(s_buf, SAVE_STATS_SIZE, "BS2T", 1);
    CHECK_EQ_INT(save_stats_ok(s_buf, SAVE_STATS_SIZE), 1); /* back to good */
    CHECK_EQ_INT(save_stats_unpack(s_buf, SAVE_STATS_SIZE, &b), 1);
    CHECK_EQ_INT(same(&a, &b), 1);
}

static void write_bytes(const char *path, const void *p, size_t n)
{
    FILE *f = fopen(path, "wb");

    CHECK_EQ_INT(f != NULL, 1);
    if (f != NULL) {
        if (n > 0)
            fwrite(p, 1, n, f);
        fclose(f);
    }
}

static void test_files(void)
{
    char path[SAVE_PATH_MAX + 16];
    uint8_t junk[200];
    Stats a, b;
    int i;

    CHECK_EQ_INT(save_root_make(ROOT), 1);
    CHECK_EQ_INT(save_world_open(&s_sw, ROOT, 1, true), 1);
    snprintf(path, sizeof path, "%s/stats.dat", s_sw.dir);
    remove(path);
    /* No file (a new world, or one from before row 7-06): all 0. */
    fill(&b);
    CHECK_EQ_INT(save_stats_read(&s_sw, &b), 0);
    CHECK_EQ_INT(all_zero(&b), 1);
    /* A job adds it, the job writes it, the read brings it back. */
    fill(&a);
    memset(&s_job, 0, sizeof s_job);
    CHECK_EQ_INT(save_stats_job_add(&s_job, &a, &s_sw), 1);
    CHECK_EQ_INT(s_job.n, 1);
    CHECK_EQ_INT((int)s_job.file[0].n, SAVE_STATS_SIZE);
    CHECK_EQ_INT(save_job_run(&s_job), 1);
    CHECK_EQ_INT(save_job_end(&s_job, NULL), 1);
    stats_init(&b);
    CHECK_EQ_INT(save_stats_read(&s_sw, &b), 1);
    CHECK_EQ_INT(same(&a, &b), 1);
    /* Damaged, short, empty, long and garbage files: all 0. */
    save_stats_pack(&a, s_buf);
    s_buf[30] ^= 0x40;
    write_bytes(path, s_buf, SAVE_STATS_SIZE);
    fill(&b);
    CHECK_EQ_INT(save_stats_read(&s_sw, &b), 0);
    CHECK_EQ_INT(all_zero(&b), 1);
    save_stats_pack(&a, s_buf);
    write_bytes(path, s_buf, SAVE_STATS_SIZE - 4);
    fill(&b);
    CHECK_EQ_INT(save_stats_read(&s_sw, &b), 0);
    CHECK_EQ_INT(all_zero(&b), 1);
    write_bytes(path, s_buf, 0);
    fill(&b);
    CHECK_EQ_INT(save_stats_read(&s_sw, &b), 0);
    CHECK_EQ_INT(all_zero(&b), 1);
    memset(junk, 0, sizeof junk);
    memcpy(junk, s_buf, SAVE_STATS_SIZE); /* a good file with more after it */
    write_bytes(path, junk, SAVE_STATS_SIZE + 1);
    fill(&b);
    CHECK_EQ_INT(save_stats_read(&s_sw, &b), 0);
    CHECK_EQ_INT(all_zero(&b), 1);
    for (i = 0; i < (int)sizeof junk; i++)
        junk[i] = (uint8_t)(i * 7 + 3);
    write_bytes(path, junk, sizeof junk);
    fill(&b);
    CHECK_EQ_INT(save_stats_read(&s_sw, &b), 0);
    CHECK_EQ_INT(all_zero(&b), 1);
    /* Another version on disk. */
    seal_as(s_buf, SAVE_STATS_SIZE, "BS2T", 2);
    write_bytes(path, s_buf, SAVE_STATS_SIZE);
    fill(&b);
    CHECK_EQ_INT(save_stats_read(&s_sw, &b), 0);
    CHECK_EQ_INT(all_zero(&b), 1);
    /* No stats or no folder: the job adds nothing and does not fail. */
    memset(&s_job, 0, sizeof s_job);
    CHECK_EQ_INT(save_stats_job_add(&s_job, NULL, &s_sw), 1);
    CHECK_EQ_INT(save_stats_job_add(&s_job, &a, NULL), 1);
    CHECK_EQ_INT(s_job.n + s_job.failed, 0);
    /* A full job counts a failure and adds nothing. */
    s_job.n = SAVE_JOB_FILES;
    CHECK_EQ_INT(save_stats_job_add(&s_job, &a, &s_sw), 0);
    CHECK_EQ_INT(s_job.n, SAVE_JOB_FILES);
    CHECK_EQ_INT(s_job.failed, 1);
    s_job.n = SAVE_JOB_FILES - 1; /* the last place still takes it */
    s_job.failed = 0;
    CHECK_EQ_INT(save_stats_job_add(&s_job, &a, &s_sw), 1);
    CHECK_EQ_INT(s_job.n, SAVE_JOB_FILES);
    free(s_job.file[SAVE_JOB_FILES - 1].data);
    save_world_close(&s_sw);
    remove(path);
}

void test_save_stats(void)
{
    test_pack();
    test_bad();
    test_files();
}
