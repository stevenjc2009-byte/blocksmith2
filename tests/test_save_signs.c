#include <stdio.h>
#include <string.h>

#include "save.h"
#include "save_internal.h"
#include "save_signs.h"
#include "save_stats.h"
#include "test.h"
#include "test_backup_files.h"
#include "weather.h"
#include "world_coords.h"

/* Row 7-10: signs.dat: packing and reading, a world folder's file written
 * by a save job and read back, and every kind of bad file (damaged, too
 * many signs, a letter the font lacks, a place twice) leaving every sign
 * blank without stopping anything. */

#define ROOT "build-host/signtest"

static Signs s_a, s_b;
static SaveWorld s_sw;
static SaveJob s_job;
static Stats s_st;
static uint8_t s_stat[SAVE_STATS_SIZE];
static uint8_t s_buf[SAVE_SIGNS_MAX + SAVE_SIGN_BYTES], s_got[SAVE_SIGNS_MAX + SAVE_SIGN_BYTES];

static void fill(Signs *ss)
{
    sign_init(ss);
    sign_write(ss, 1, 64, -2, "hello\nworld");
    sign_write(ss, -300, 0, 70000, "ABCDEFGHIJKL\nABCDEFGHIJKL\nABCDEFGHIJKL\nABCDEFGHIJKL");
    sign_write(ss, 5, WORLD_HEIGHT - 1, 5, "\n\n\n-9-");
}

static int same(Signs *a, Signs *b)
{
    int i, k;

    if (sign_used(a) != sign_used(b))
        return 0;
    for (i = 0; i < SIGN_MAX; i++) {
        const Sign *s = &a->sign[i];
        const Sign *t;

        if (!s->used)
            continue;
        t = sign_at(b, s->x, s->y, s->z);
        if (t == NULL)
            return 0;
        for (k = 0; k < SIGN_LINES; k++)
            if (strcmp(s->line[k], t->line[k]) != 0)
                return 0;
    }
    return 1;
}

static void test_pack(void)
{
    size_t n;
    int i;

    fill(&s_a);
    n = save_signs_size(&s_a);
    CHECK_EQ_INT((int)n, 12 + 3 * (12 + 48) + 4);
    CHECK_EQ_INT((int)save_signs_pack(&s_a, s_buf), (int)n);
    CHECK_EQ_INT(memcmp(s_buf, "BS2X", 4), 0); /* its own: stats.dat is "BS2T" */
    CHECK_EQ_INT((int)get32(s_buf + 4), 1); /* version 1 */
    CHECK_EQ_INT((int)get32(s_buf + 8), 3);
    CHECK_EQ_INT(save_signs_ok(s_buf, (long)n), 1);
    CHECK_EQ_INT(save_signs_unpack(s_buf, (long)n, &s_b), 1);
    CHECK_EQ_INT(same(&s_a, &s_b), 1);
    CHECK_EQ_INT(same(&s_b, &s_a), 1);
    /* No signs is a good file too. */
    sign_init(&s_a);
    n = save_signs_pack(&s_a, s_buf);
    CHECK_EQ_INT((int)n, 16);
    fill(&s_b);
    CHECK_EQ_INT(save_signs_unpack(s_buf, (long)n, &s_b), 1);
    CHECK_EQ_INT(sign_used(&s_b), 0);
    /* All SIGN_MAX fit, and come back. */
    for (i = 0; i < SIGN_MAX; i++)
        sign_write(&s_a, i, 10, -i, "ABC DEF\n123");
    n = save_signs_pack(&s_a, s_buf);
    CHECK_EQ_INT((int)n, (int)SAVE_SIGNS_MAX);
    CHECK_EQ_INT(save_signs_unpack(s_buf, (long)n, &s_b), 1);
    CHECK_EQ_INT(sign_used(&s_b), SIGN_MAX);
    CHECK_EQ_INT(same(&s_a, &s_b), 1);
}

static void reseal(size_t n)
{
    seal_as(s_buf, n, "BS2X", 1);
}

static void test_bad(void)
{
    size_t n, k;
    uint8_t *line0 = s_buf + 12 + 12; /* the first sign's first line */

    fill(&s_a);
    n = save_signs_pack(&s_a, s_buf);
    CHECK_EQ_INT(save_signs_ok(s_buf, (long)n - 1), 0); /* short */
    CHECK_EQ_INT(save_signs_ok(s_buf, 0), 0);
    CHECK_EQ_INT(save_signs_ok(s_buf, 15), 0);
    s_buf[30] ^= 1; /* damaged: the CRC no longer fits */
    CHECK_EQ_INT(save_signs_ok(s_buf, (long)n), 0);
    fill(&s_b);
    CHECK_EQ_INT(save_signs_unpack(s_buf, (long)n, &s_b), 0);
    CHECK_EQ_INT(sign_used(&s_b), 3); /* untouched */
    save_signs_pack(&s_a, s_buf);
    s_buf[4] = 2; /* another version */
    CHECK_EQ_INT(save_signs_ok(s_buf, (long)n), 0);
    seal_as(s_buf, n, "BS2X", 2); /* sealed as version 2: still not this one */
    CHECK_EQ_INT(save_signs_ok(s_buf, (long)n), 0);
    save_signs_pack(&s_a, s_buf);
    s_buf[0] = 'X'; /* another file */
    CHECK_EQ_INT(save_signs_ok(s_buf, (long)n), 0);
    save_signs_pack(&s_a, s_buf);
    seal_as(s_buf, n, "BS2M", 1); /* map.dat's mark */
    CHECK_EQ_INT(save_signs_ok(s_buf, (long)n), 0);
    /* An old file carries stats.dat's mark "BS2T" and is still taken; as version 2 it is not. */
    save_signs_pack(&s_a, s_buf);
    seal_as(s_buf, n, "BS2T", 1);
    CHECK_EQ_INT(save_signs_ok(s_buf, (long)n), 1);
    CHECK_EQ_INT(save_signs_unpack(s_buf, (long)n, &s_b), 1);
    CHECK_EQ_INT(same(&s_a, &s_b), 1);
    seal_as(s_buf, n, "BS2T", 2);
    CHECK_EQ_INT(save_signs_ok(s_buf, (long)n), 0);
    /* Re-sealed (so the CRC fits) each time: a count that is not the size... */
    save_signs_pack(&s_a, s_buf);
    put32(s_buf + 8, 2);
    reseal(n);
    CHECK_EQ_INT(save_signs_ok(s_buf, (long)n), 0);
    /* ...and more signs than SIGN_MAX, though the size fits the count. */
    sign_init(&s_a);
    for (k = 0; k < SIGN_MAX; k++)
        sign_write(&s_a, (int)k, 10, 0, "A");
    n = save_signs_pack(&s_a, s_buf);
    memcpy(s_buf + n - 4, s_buf + 12, SAVE_SIGN_BYTES); /* one more sign... */
    put32(s_buf + n - 4, 999);                          /* ...at a new place */
    put32(s_buf + 8, SIGN_MAX + 1);
    n += SAVE_SIGN_BYTES;
    reseal(n);
    CHECK_EQ_INT(save_signs_ok(s_buf, (long)n), 0);
    CHECK_EQ_INT(save_signs_unpack(s_buf, (long)n, &s_b), 0);
    /* The good file again, and each of its rules broken alone. */
    fill(&s_a);
    n = save_signs_pack(&s_a, s_buf);
    CHECK_EQ_INT(save_signs_ok(s_buf, (long)n), 1);
    line0[0] = 'a'; /* a small letter: the font lacks it */
    reseal(n);
    CHECK_EQ_INT(save_signs_ok(s_buf, (long)n), 0);
    line0[0] = '!';
    reseal(n);
    CHECK_EQ_INT(save_signs_ok(s_buf, (long)n), 0);
    line0[0] = 'H';
    reseal(n);
    CHECK_EQ_INT(save_signs_ok(s_buf, (long)n), 1); /* back to good: the sealing is right */
    line0[7] = 'Z'; /* a letter after the line's end */
    reseal(n);
    CHECK_EQ_INT(save_signs_ok(s_buf, (long)n), 0);
    line0[7] = 0;
    line0[SIGN_LINE_MAX - 1] = 'Z'; /* in the line's last byte, after its end */
    reseal(n);
    CHECK_EQ_INT(save_signs_ok(s_buf, (long)n), 0);
    line0[SIGN_LINE_MAX - 1] = 0;
    put32(s_buf + 12 + 4, (uint32_t)WORLD_HEIGHT); /* off the top */
    reseal(n);
    CHECK_EQ_INT(save_signs_ok(s_buf, (long)n), 0);
    put32(s_buf + 12 + 4, (uint32_t)-1); /* under the bottom */
    reseal(n);
    CHECK_EQ_INT(save_signs_ok(s_buf, (long)n), 0);
    put32(s_buf + 12 + 4, 64);
    reseal(n);
    CHECK_EQ_INT(save_signs_ok(s_buf, (long)n), 1);
    memcpy(s_buf + 12 + SAVE_SIGN_BYTES, s_buf + 12, 12); /* the same place twice */
    reseal(n);
    CHECK_EQ_INT(save_signs_ok(s_buf, (long)n), 0);
}

static void file_put(const char *path, const uint8_t *data, size_t n)
{
    FILE *f = fopen(path, "wb");

    CHECK_EQ_INT(f != NULL, 1);
    if (f != NULL) {
        fwrite(data, 1, n, f);
        fclose(f);
    }
}

static void test_files(void)
{
    char path[SAVE_PATH_MAX + 16];
    size_t n;

    CHECK_EQ_INT(save_root_make(ROOT), 1);
    CHECK_EQ_INT(save_world_open(&s_sw, ROOT, 1, true), 1);
    snprintf(path, sizeof path, "%s/signs.dat", s_sw.dir);
    remove(path);
    /* No file: every sign blank, and the read says so. */
    fill(&s_b);
    CHECK_EQ_INT(save_signs_read(&s_sw, &s_b), 0);
    CHECK_EQ_INT(sign_used(&s_b), 0);
    /* A job adds it, the job writes it, the read brings it back. */
    fill(&s_a);
    memset(&s_job, 0, sizeof s_job);
    CHECK_EQ_INT(save_signs_job_add(&s_job, &s_a, &s_sw), 1);
    CHECK_EQ_INT(s_job.n, 1);
    CHECK_EQ_INT(save_job_run(&s_job), 1);
    CHECK_EQ_INT(save_job_end(&s_job, NULL), 1);
    CHECK_EQ_INT(save_signs_read(&s_sw, &s_b), 1);
    CHECK_EQ_INT(same(&s_a, &s_b), 1);
    /* The job packed it then: words changed after are not in the file. */
    memset(&s_job, 0, sizeof s_job);
    CHECK_EQ_INT(save_signs_job_add(&s_job, &s_a, &s_sw), 1);
    sign_write(&s_a, 1, 64, -2, "changed");
    CHECK_EQ_INT(save_job_run(&s_job), 1);
    CHECK_EQ_INT(save_job_end(&s_job, NULL), 1);
    CHECK_EQ_INT(save_signs_read(&s_sw, &s_b), 1);
    CHECK_EQ_INT(strcmp(sign_at(&s_b, 1, 64, -2)->line[0], "HELLO"), 0);
    /* An old signs.dat (stats.dat's mark "BS2T") still gives its words back. */
    fill(&s_a);
    n = save_signs_pack(&s_a, s_buf);
    seal_as(s_buf, n, "BS2T", 1);
    file_put(path, s_buf, n);
    sign_init(&s_b);
    CHECK_EQ_INT(save_signs_read(&s_sw, &s_b), 1);
    CHECK_EQ_INT(same(&s_a, &s_b), 1);
    /* A stats.dat's bytes in its place are not signs; and signs are not stats. */
    stats_init(&s_st);
    s_st.n[STATS_WALKED] = 5;
    save_stats_pack(&s_st, s_stat);
    file_put(path, s_stat, SAVE_STATS_SIZE);
    fill(&s_b);
    CHECK_EQ_INT(save_signs_read(&s_sw, &s_b), 0);
    CHECK_EQ_INT(sign_used(&s_b), 0);
    CHECK_EQ_INT(save_signs_ok(s_stat, SAVE_STATS_SIZE), 0);
    CHECK_EQ_INT(save_stats_ok(s_buf, (long)n), 0);
    sign_init(&s_a); /* no signs: its 16 bytes, new mark */
    n = save_signs_pack(&s_a, s_buf);
    CHECK_EQ_INT(save_stats_ok(s_buf, (long)n), 0);
    /* A damaged file on disk: every sign blank. */
    fill(&s_a);
    n = save_signs_pack(&s_a, s_buf);
    s_buf[40] ^= 0x10;
    file_put(path, s_buf, n);
    fill(&s_b);
    CHECK_EQ_INT(save_signs_read(&s_sw, &s_b), 0);
    CHECK_EQ_INT(sign_used(&s_b), 0);
    /* A short file, then an empty one, then one far too big. */
    file_put(path, (const uint8_t *)"BS2X", 4);
    fill(&s_b);
    CHECK_EQ_INT(save_signs_read(&s_sw, &s_b), 0);
    CHECK_EQ_INT(sign_used(&s_b), 0);
    file_put(path, s_buf, 0);
    CHECK_EQ_INT(save_signs_read(&s_sw, &s_b), 0);
    memset(s_buf, 'A', sizeof s_buf);
    file_put(path, s_buf, sizeof s_buf);
    fill(&s_b);
    CHECK_EQ_INT(save_signs_read(&s_sw, &s_b), 0);
    CHECK_EQ_INT(sign_used(&s_b), 0);
    /* No store or no folder: the job adds nothing and does not fail. */
    memset(&s_job, 0, sizeof s_job);
    CHECK_EQ_INT(save_signs_job_add(&s_job, NULL, &s_sw), 1);
    CHECK_EQ_INT(save_signs_job_add(&s_job, &s_a, NULL), 1);
    CHECK_EQ_INT(s_job.n, 0);
    /* A full job counts a failure and adds nothing. */
    s_job.n = SAVE_JOB_FILES;
    CHECK_EQ_INT(save_signs_job_add(&s_job, &s_a, &s_sw), 0);
    CHECK_EQ_INT(s_job.failed, 1);
    save_world_close(&s_sw);
    remove(path);
}

/* Backups copy signs.dat and put it back; a damaged one is left out. */
static void test_backup(void)
{
    SaveInfo info;
    size_t n;
    long got;

    wipe(ROOT);
    CHECK_EQ_INT(save_root_make(ROOT), 1);
    CHECK_EQ_INT(save_world_open(&s_sw, ROOT, 1, true), 1);
    fill(&s_a);
    n = save_signs_pack(&s_a, s_buf);
    CHECK_EQ_INT(file_write(ROOT "/worlds/1/signs.dat", s_buf, n), 1);
    memset(&info, 0, sizeof info);
    gamerules_new(&info.rules);
    info.health = 20;
    info.food = 20;
    weather_init(&info.weather, 1);
    CHECK_EQ_INT(save_world_write(&s_sw, &info), 1);
    save_world_close(&s_sw);
    CHECK_EQ_INT(save_backup_make(ROOT, 1), 1);
    got = file_read(ROOT "/backups/1/signs.dat", s_got, sizeof s_got);
    CHECK_EQ_INT(got == (long)n && memcmp(s_got, s_buf, n) == 0, 1);
    remove(ROOT "/worlds/1/signs.dat");
    CHECK_EQ_INT(save_backup_restore(ROOT, 1), 1);
    got = file_read(ROOT "/worlds/1/signs.dat", s_got, sizeof s_got);
    CHECK_EQ_INT(got == (long)n && memcmp(s_got, s_buf, n) == 0, 1);
    s_buf[30] ^= 2;
    CHECK_EQ_INT(file_write(ROOT "/worlds/1/signs.dat", s_buf, n), 1);
    CHECK_EQ_INT(save_backup_make(ROOT, 1), 1);
    CHECK_EQ_INT(file_read(ROOT "/backups/1/signs.dat", s_got, sizeof s_got), -1);
    wipe(ROOT);
}

void test_save_signs(void)
{
    test_pack();
    test_bad();
    test_files();
    test_backup();
}
