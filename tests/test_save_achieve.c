#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "save.h"
#include "save_achieve.h"
#include "save_internal.h"
#include "test.h"
#include "test_backup_files.h"
#include "weather.h"

/* Row 7-07: achievements.dat: its bytes in order, a world folder's file
 * written by a save job and read back, every kind of bad file reading as
 * none earned without stopping anything, room for it in a full save job,
 * and backups copying it and putting it back (a damaged one left out). */

#define ROOT "build-host/achievetest"

static SaveWorld s_sw;
static SaveJob s_job;
static uint8_t s_buf[SAVE_ACHIEVE_SIZE], s_got[SAVE_ACHIEVE_SIZE + 8];

/* Some earned (the first and last among them), a banner waiting. */
static void fill(Achieve *a)
{
    achieve_init(a);
    a->on = true;
    achieve_earn(a, 0);
    achieve_earn(a, ACHIEVE_SLEEP);
    achieve_earn(a, ACHIEVE_COUNT - 1);
}

static uint32_t k_some = (1u << 0) | (1u << ACHIEVE_SLEEP) | (1u << (ACHIEVE_COUNT - 1));

static int none(const Achieve *a)
{
    return a->earned == 0 && a->waiting == 0 && a->banner == ACHIEVE_NONE && !a->on;
}

static void test_pack(void)
{
    Achieve a, b;

    CHECK_EQ_INT(SAVE_ACHIEVE_SIZE, 20); /* mark, version, count, the bits, CRC */
    fill(&a);
    save_achieve_pack(&a, s_buf);
    CHECK_EQ_INT(memcmp(s_buf, "BS2G", 4), 0);
    CHECK_EQ_INT((int)get32(s_buf + 4), 1);
    CHECK_EQ_INT((int)get32(s_buf + 8), ACHIEVE_COUNT);
    CHECK_EQ_INT(get32(s_buf + 12) == k_some, 1);
    CHECK_EQ_INT(s_buf[12], 1); /* goal 0 the lowest bit, low byte first */
    CHECK_EQ_INT(s_buf[12 + (ACHIEVE_COUNT - 1) / 8], 1 << ((ACHIEVE_COUNT - 1) % 8)); /* the last goal's bit */
    CHECK_EQ_INT(sealed_as(s_buf, SAVE_ACHIEVE_SIZE, "BS2G", 1), 1);
    CHECK_EQ_INT(save_achieve_ok(s_buf, SAVE_ACHIEVE_SIZE), 1);
    /* Back: the earned ones only; banners waiting are not kept. */
    fill(&b);
    b.earned = 0;
    CHECK_EQ_INT(save_achieve_unpack(s_buf, SAVE_ACHIEVE_SIZE, &b), 1);
    CHECK_EQ_INT(b.earned == k_some, 1);
    CHECK_EQ_INT(b.waiting == 0 && b.banner == ACHIEVE_NONE && !b.on, 1);
    /* None earned packs and comes back as none. */
    achieve_init(&a);
    save_achieve_pack(&a, s_buf);
    CHECK_EQ_INT(save_achieve_unpack(s_buf, SAVE_ACHIEVE_SIZE, &b), 1);
    CHECK_EQ_INT(none(&b), 1);
}

static void test_bad(void)
{
    Achieve a, b;

    fill(&a);
    save_achieve_pack(&a, s_buf);
    CHECK_EQ_INT(save_achieve_ok(s_buf, SAVE_ACHIEVE_SIZE - 1), 0); /* short */
    CHECK_EQ_INT(save_achieve_ok(s_buf, SAVE_ACHIEVE_SIZE + 1), 0); /* long */
    CHECK_EQ_INT(save_achieve_ok(s_buf, 0), 0);
    s_buf[13] ^= 4; /* damaged */
    CHECK_EQ_INT(save_achieve_ok(s_buf, SAVE_ACHIEVE_SIZE), 0);
    fill(&b);
    CHECK_EQ_INT(save_achieve_unpack(s_buf, SAVE_ACHIEVE_SIZE, &b), 0);
    CHECK_EQ_INT(none(&b), 1);
    save_achieve_pack(&a, s_buf);
    seal_as(s_buf, SAVE_ACHIEVE_SIZE, "BS2T", 1); /* another file's mark, sealed */
    CHECK_EQ_INT(save_achieve_ok(s_buf, SAVE_ACHIEVE_SIZE), 0);
    save_achieve_pack(&a, s_buf);
    seal_as(s_buf, SAVE_ACHIEVE_SIZE, "BS2G", 2); /* another version, sealed */
    CHECK_EQ_INT(save_achieve_ok(s_buf, SAVE_ACHIEVE_SIZE), 0);
    save_achieve_pack(&a, s_buf);
    put32(s_buf + 8, ACHIEVE_COUNT + 1); /* another count, sealed */
    seal_as(s_buf, SAVE_ACHIEVE_SIZE, "BS2G", 1);
    CHECK_EQ_INT(save_achieve_ok(s_buf, SAVE_ACHIEVE_SIZE), 0);
    put32(s_buf + 8, ACHIEVE_COUNT);
    put32(s_buf + 12, k_some | (1u << ACHIEVE_COUNT)); /* a goal past the last, sealed */
    seal_as(s_buf, SAVE_ACHIEVE_SIZE, "BS2G", 1);
    CHECK_EQ_INT(save_achieve_ok(s_buf, SAVE_ACHIEVE_SIZE), 0);
    fill(&b);
    CHECK_EQ_INT(save_achieve_unpack(s_buf, SAVE_ACHIEVE_SIZE, &b), 0);
    CHECK_EQ_INT(none(&b), 1);
    put32(s_buf + 12, k_some);
    seal_as(s_buf, SAVE_ACHIEVE_SIZE, "BS2G", 1);
    CHECK_EQ_INT(save_achieve_ok(s_buf, SAVE_ACHIEVE_SIZE), 1); /* back to good */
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

/* Read path's file into a fresh Achieve: was it taken, and is it none? */
static void read_none(const char *path, const void *p, size_t n)
{
    Achieve b;

    write_bytes(path, p, n);
    fill(&b);
    CHECK_EQ_INT(save_achieve_read(&s_sw, &b), 0);
    CHECK_EQ_INT(none(&b), 1);
}

static void test_files(void)
{
    char path[SAVE_PATH_MAX + 20];
    uint8_t junk[64];
    Achieve a, b;
    int i;

    CHECK_EQ_INT(save_root_make(ROOT), 1);
    CHECK_EQ_INT(save_world_open(&s_sw, ROOT, 1, true), 1);
    snprintf(path, sizeof path, "%s/achievements.dat", s_sw.dir);
    remove(path);
    /* No file (a new world, or one from before row 7-07): none earned. */
    fill(&b);
    CHECK_EQ_INT(save_achieve_read(&s_sw, &b), 0);
    CHECK_EQ_INT(none(&b), 1);
    /* A job adds it, the job writes it, the read brings it back. */
    fill(&a);
    memset(&s_job, 0, sizeof s_job);
    CHECK_EQ_INT(save_achieve_job_add(&s_job, &a, &s_sw), 1);
    CHECK_EQ_INT(s_job.n, 1);
    CHECK_EQ_INT((int)s_job.file[0].n, SAVE_ACHIEVE_SIZE);
    CHECK_EQ_INT(strcmp(s_job.file[0].path, path), 0);
    CHECK_EQ_INT(save_job_run(&s_job), 1);
    CHECK_EQ_INT(save_job_end(&s_job, NULL), 1);
    achieve_init(&b);
    CHECK_EQ_INT(save_achieve_read(&s_sw, &b), 1);
    CHECK_EQ_INT(b.earned == k_some && b.waiting == 0, 1);
    /* Damaged, short, empty, long, garbage and another version: none. */
    save_achieve_pack(&a, s_buf);
    s_buf[16] ^= 0x40;
    read_none(path, s_buf, SAVE_ACHIEVE_SIZE);
    save_achieve_pack(&a, s_buf);
    read_none(path, s_buf, SAVE_ACHIEVE_SIZE - 4);
    read_none(path, s_buf, 0);
    memset(junk, 0, sizeof junk);
    memcpy(junk, s_buf, SAVE_ACHIEVE_SIZE); /* a good file with more after it */
    read_none(path, junk, SAVE_ACHIEVE_SIZE + 1);
    for (i = 0; i < (int)sizeof junk; i++)
        junk[i] = (uint8_t)(i * 7 + 3);
    read_none(path, junk, sizeof junk);
    seal_as(s_buf, SAVE_ACHIEVE_SIZE, "BS2G", 2);
    read_none(path, s_buf, SAVE_ACHIEVE_SIZE);
    /* No achievements or no folder: the job adds nothing and does not fail. */
    memset(&s_job, 0, sizeof s_job);
    CHECK_EQ_INT(save_achieve_job_add(&s_job, NULL, &s_sw), 1);
    CHECK_EQ_INT(save_achieve_job_add(&s_job, &a, NULL), 1);
    CHECK_EQ_INT(s_job.n + s_job.failed, 0);
    /* A full job counts a failure and adds nothing. */
    s_job.n = SAVE_JOB_FILES;
    CHECK_EQ_INT(save_achieve_job_add(&s_job, &a, &s_sw), 0);
    CHECK_EQ_INT(s_job.n == SAVE_JOB_FILES && s_job.failed == 1, 1);
    /* Room after every chunk slot, the five files with them, map.dat,
     * stats.dat and signs.dat: it is the last. */
    CHECK_EQ_INT(SAVE_JOB_FILES, WORLD_SLOTS * WORLD_SLOTS + SAVE_PEND_MAX + 13); /* und-: + under.dat; PLAY-1: + armor.dat; OPT-14b: + held; UI-1: + waypoints.dat; v0.4.0: + prefs.dat */
    s_job.n = WORLD_SLOTS * WORLD_SLOTS + SAVE_PEND_MAX + 5 + 3 + 1 + 1 + 1 + 1; /* und-: under.dat, PLAY-1: armor.dat after it, UI-1: waypoints.dat, v0.4.0: prefs.dat */
    s_job.failed = 0;
    CHECK_EQ_INT(save_achieve_job_add(&s_job, &a, &s_sw), 1);
    CHECK_EQ_INT(s_job.n == SAVE_JOB_FILES && s_job.failed == 0, 1);
    free(s_job.file[SAVE_JOB_FILES - 1].data);
    save_world_close(&s_sw);
    remove(path);
}

/* Backups copy achievements.dat and put it back; a damaged one is left out. */
static void test_backup(void)
{
    SaveInfo info;
    Achieve a;
    long got;

    wipe(ROOT);
    CHECK_EQ_INT(save_root_make(ROOT), 1);
    CHECK_EQ_INT(save_world_open(&s_sw, ROOT, 1, true), 1);
    fill(&a);
    save_achieve_pack(&a, s_buf);
    CHECK_EQ_INT(file_write(ROOT "/worlds/1/achievements.dat", s_buf, SAVE_ACHIEVE_SIZE), 1);
    memset(&info, 0, sizeof info);
    gamerules_new(&info.rules);
    info.health = 20;
    info.food = 20;
    weather_init(&info.weather, 1);
    CHECK_EQ_INT(save_world_write(&s_sw, &info), 1);
    save_world_close(&s_sw);
    CHECK_EQ_INT(save_backup_make(ROOT, 1), 1);
    got = file_read(ROOT "/backups/1/achievements.dat", s_got, sizeof s_got);
    CHECK_EQ_INT(got == SAVE_ACHIEVE_SIZE && memcmp(s_got, s_buf, SAVE_ACHIEVE_SIZE) == 0, 1);
    remove(ROOT "/worlds/1/achievements.dat");
    CHECK_EQ_INT(save_backup_restore(ROOT, 1), 1);
    got = file_read(ROOT "/worlds/1/achievements.dat", s_got, sizeof s_got);
    CHECK_EQ_INT(got == SAVE_ACHIEVE_SIZE && memcmp(s_got, s_buf, SAVE_ACHIEVE_SIZE) == 0, 1);
    s_buf[12] ^= 2;
    CHECK_EQ_INT(file_write(ROOT "/worlds/1/achievements.dat", s_buf, SAVE_ACHIEVE_SIZE), 1);
    CHECK_EQ_INT(save_backup_make(ROOT, 1), 1);
    CHECK_EQ_INT(file_read(ROOT "/backups/1/achievements.dat", s_got, sizeof s_got), -1);
    wipe(ROOT);
}

void test_save_achieve(void)
{
    test_pack();
    test_bad();
    test_files();
    test_backup();
}
