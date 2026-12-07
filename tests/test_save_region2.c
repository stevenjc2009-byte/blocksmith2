#include <stdio.h>
#include <string.h>

#include "block.h"
#include "gamemode.h"
#include "save.h"
#include "save_io.h"
#include "save_job.h"
#include "save_region.h"
#include "test.h"
#include "test_backup_files.h"
#include "test_save_region.h"
#include "weather.h"
#include "world.h"

/* OPT-14, part two: a v0.3.1 world's chunk files folded into region files
 * as they are written (and never lost on the way), a save rewriting only
 * the region files of chunks that changed, and backups of region files. */

#define ROOT "build-host/saveregion2"
#define W1 ROOT "/worlds/1"
#define B1 ROOT "/backups/1"
#define REG_MAX (SAVE_REGION_HEAD + SAVE_REGION_SLOTS * SAVE_CHUNK_FILE_MAX)

static SaveWorld s_sw;
static World s_w;
static SaveJob s_job;
static Chunk s_c;
static uint8_t s_p[SAVE_CHUNK_FILE_MAX], s_a[REG_MAX], s_b[REG_MAX];

static int there(const char *name)
{
    char path[SAVE_PATH_MAX];
    FILE *f;

    snprintf(path, sizeof path, W1 "/%s", name);
    f = fopen(path, "rb");
    if (f != NULL)
        fclose(f);
    return f != NULL;
}

static int same(const char *a, const char *b)
{
    long na = file_read(a, s_a, sizeof s_a), nb = file_read(b, s_b, sizeof s_b);

    return na > 0 && na == nb && memcmp(s_a, s_b, (size_t)na) == 0;
}

/* Chunk (cx, cz) as version v in a file of its own, as v0.3.1 wrote it. */
static void legacy(int cx, int cz, int v, const char *suffix)
{
    char name[32], path[SAVE_PATH_MAX];
    size_t n;

    sr_fill(&s_c, cx, cz, v);
    n = save_chunk_pack(&s_c, cx, cz, s_p);
    save_chunk_name(name, cx, cz);
    snprintf(path, sizeof path, W1 "/%s%s", name, suffix);
    CHECK_EQ_INT(file_write(path, s_p, n), 1);
}

static void reopen(void)
{
    save_world_close(&s_sw);
    CHECK_EQ_INT(save_world_open(&s_sw, ROOT, 1, true), 1);
}

static void test_fold(void)
{
    wipe(ROOT);
    CHECK_EQ_INT(save_root_make(ROOT), 1);
    reopen();
    legacy(0, 0, 0, "");
    legacy(1, 1, 0, "");
    legacy(3, 3, 0, "");
    legacy(2, 2, 0, ".tmp"); /* a v0.3.1 save cut short */
    legacy(4, 0, 0, "");
    legacy(-1, -1, 0, "");
    reopen();
    CHECK_EQ_INT(s_sw.saved.count == 6 && s_sw.legacy.count == 6 && s_sw.regions.count == 0, 1);
    /* One chunk of region (0, 0) written: the region's old files go into
     * its region file, and go; the other regions' stay. */
    CHECK_EQ_INT(sr_write(&s_sw, 1, 1, 1), 1);
    CHECK_EQ_INT(there("r0z0.reg") && there("x4z0.chk") && there("x-1z-1.chk"), 1);
    CHECK_EQ_INT(there("x0z0.chk") || there("x1z1.chk") || there("x3z3.chk") || there("x2z2.chk.tmp"), 0);
    CHECK_EQ_INT(s_sw.legacy.count, 2);
    CHECK_EQ_INT(sr_reads(&s_sw, 1, 1, 1) && sr_reads(&s_sw, 0, 0, 0) && sr_reads(&s_sw, 3, 3, 0) &&
                 sr_reads(&s_sw, 2, 2, 0) && sr_reads(&s_sw, 4, 0, 0) && sr_reads(&s_sw, -1, -1, 0), 1);
    reopen();
    CHECK_EQ_INT(s_sw.saved.count == 6 && s_sw.legacy.count == 2 && s_sw.regions.count == 1, 1);
    CHECK_EQ_INT(sr_reads(&s_sw, 1, 1, 1) && sr_reads(&s_sw, 2, 2, 0) && sr_reads(&s_sw, 4, 0, 0), 1);
    /* Cut between the region file's rename and the old files' going: the
     * stale old file is not read over the region file, and goes next time. */
    legacy(1, 1, 0, "");
    reopen();
    CHECK_EQ_INT(sr_reads(&s_sw, 1, 1, 1), 1);
    CHECK_EQ_INT(sr_write(&s_sw, 0, 0, 2), 1);
    CHECK_EQ_INT(there("x1z1.chk"), 0);
    CHECK_EQ_INT(sr_reads(&s_sw, 0, 0, 2) && sr_reads(&s_sw, 1, 1, 1), 1);
    /* A write that fails (card full) leaves the old files, still read; a
     * later write puts them in. */
    legacy(4, 4, 0, "");
    legacy(5, 5, 0, "");
    reopen();
    save_fail_reset();
    g_save_fail_after = 0;
    CHECK_EQ_INT(sr_write(&s_sw, 6, 6, 1), 0);
    g_save_fail_after = -1;
    CHECK_EQ_INT(there("x4z4.chk") && there("x5z5.chk"), 1);
    CHECK_EQ_INT(sr_reads(&s_sw, 4, 4, 0) && sr_reads(&s_sw, 5, 5, 0), 1);
    CHECK_EQ_INT(sr_write(&s_sw, 6, 6, 1), 1);
    CHECK_EQ_INT(sr_reads(&s_sw, 4, 4, 0) && sr_reads(&s_sw, 5, 5, 0) && sr_reads(&s_sw, 6, 6, 1), 1);
    reopen();
    CHECK_EQ_INT(sr_reads(&s_sw, 4, 4, 0) && sr_reads(&s_sw, 5, 5, 0) && sr_reads(&s_sw, 6, 6, 1), 1);
    CHECK_EQ_INT(sr_write(&s_sw, 6, 6, 2), 1);
    CHECK_EQ_INT(there("x4z4.chk") || there("x5z5.chk"), 0);
    reopen();
    CHECK_EQ_INT(sr_reads(&s_sw, 4, 4, 0) && sr_reads(&s_sw, 5, 5, 0) && sr_reads(&s_sw, 6, 6, 2), 1);
    save_world_close(&s_sw);
}

/* v0.3.1 files (0, 0), (1, 1), (3, 3) and (4, 0); the write of (1, 1)
 * that folds the first three in fails from the n-th card operation on
 * (dead: a power cut; once: only that one fails; else a card full).
 * Opened again, nothing is lost, and the next write folds them in. */
static int fold_cut(int n, bool dead, bool once)
{
    int a;

    wipe(ROOT);
    CHECK_EQ_INT(save_root_make(ROOT), 1);
    reopen();
    legacy(0, 0, 0, "");
    legacy(1, 1, 0, "");
    legacy(3, 3, 0, "");
    legacy(4, 0, 0, "");
    reopen();
    save_fail_reset();
    g_save_fail_after = n;
    g_save_fail_dead = dead;
    g_save_fail_once = once;
    a = sr_write(&s_sw, 1, 1, 1);
    g_save_fail_after = -1;
    g_save_fail_dead = g_save_fail_once = false;
    reopen();
    CHECK_EQ_INT(sr_reads(&s_sw, 0, 0, 0) && sr_reads(&s_sw, 3, 3, 0) && sr_reads(&s_sw, 4, 0, 0), 1);
    CHECK_EQ_INT(sr_reads(&s_sw, 1, 1, 1) || (!a && sr_reads(&s_sw, 1, 1, 0)), 1);
    CHECK_EQ_INT(sr_write(&s_sw, 2, 2, 2), 1);
    reopen();
    CHECK_EQ_INT(sr_reads(&s_sw, 0, 0, 0) && sr_reads(&s_sw, 3, 3, 0) && sr_reads(&s_sw, 2, 2, 2), 1);
    CHECK_EQ_INT(there("x0z0.chk") || there("x1z1.chk") || there("x3z3.chk") || there("r0z0.reg.tmp"), 0);
    CHECK_EQ_INT(there("x4z0.chk"), 1);
    save_world_close(&s_sw);
    return a;
}

static void test_fold_cut(void)
{
    int mode, n, ended;

    for (mode = 0; mode < 3; mode++) {
        ended = -1;
        for (n = 0; n < 40 && ended < 0; n++)
            if (fold_cut(n, mode == 1, mode == 2) && mode != 2)
                ended = n;
        if (mode != 2)
            CHECK_EQ_INT(ended >= 5, 1);
    }
}

/* The file's head spoilt and a whole .tmp beside it (cut after the .tmp was
 * written, then the card spoilt the old file): the next write starts from
 * the .tmp, so its chunks are kept, not written over. */
static void test_tmp_first(void)
{
    long n;

    wipe(ROOT);
    CHECK_EQ_INT(save_root_make(ROOT), 1);
    reopen();
    CHECK_EQ_INT(sr_write(&s_sw, 0, 0, 1) && sr_write(&s_sw, 1, 1, 1), 1);
    n = file_read(W1 "/r0z0.reg", s_a, sizeof s_a);
    CHECK_EQ_INT(n > SAVE_REGION_HEAD && file_write(W1 "/r0z0.reg.tmp", s_a, (size_t)n), 1);
    s_a[0] ^= 0xff;
    CHECK_EQ_INT(file_write(W1 "/r0z0.reg", s_a, (size_t)n), 1);
    reopen();
    CHECK_EQ_INT(sr_write(&s_sw, 2, 2, 1), 1);
    reopen();
    CHECK_EQ_INT(sr_reads(&s_sw, 0, 0, 1) && sr_reads(&s_sw, 1, 1, 1) && sr_reads(&s_sw, 2, 2, 1), 1);
    CHECK_EQ_INT(there("r0z0.reg.tmp"), 0);
    save_world_close(&s_sw);
}

/* A save as savebg.c makes one. */
static void job_save(void)
{
    SaveInfo info;
    SaveSettings set = { .view = 3, .last = 1, .look = SAVE_LOOK_DEFAULT };

    memset(&info, 0, sizeof info);
    info.seed = 2026;
    info.y = 80.0f;
    weather_init(&info.weather, 2026);
    gamerules_new(&info.rules);
    memset(&g_save_cost, 0, sizeof g_save_cost);
    save_job_take(&s_job, &s_w, NULL, NULL, &s_sw, &info, ROOT, &set);
    CHECK_EQ_INT(save_job_run(&s_job), 1);
    CHECK_EQ_INT(save_job_end(&s_job, &s_w), 1);
}

static long save_ops(void)
{
    return g_save_cost.opens + g_save_cost.removes + g_save_cost.renames;
}

/* 8 x 8 chunks changed: one write per region file (4), not per chunk; then
 * one block: only its region file is written again. Then backed up. */
static void test_dirty(void)
{
    int cx, cz;
    long reg;

    wipe(ROOT);
    CHECK_EQ_INT(save_root_make(ROOT), 1);
    reopen();
    world_init(&s_w, 2026);
    world_set_store(&s_w, &s_sw.store);
    for (cz = -4; cz < 4; cz++)
        for (cx = -4; cx < 4; cx++) {
            world_load(&s_w, cx, cz);
            world_set(&s_w, cx * CHUNK_SIZE + 5, 100, cz * CHUNK_SIZE + 7, BLOCK_STONE);
        }
    job_save();
    CHECK_EQ_INT(there("r-1z-1.reg") && there("r0z-1.reg") && there("r-1z0.reg") && there("r0z0.reg"), 1);
    CHECK_EQ_INT(there("x0z0.chk"), 0);
    /* 4 region files at 4 each (open the old, write the new, remove, rename),
     * world.dat, boxes.dat and settings.dat at 3 */
    CHECK_EQ_INT(save_ops() <= 4 * 4 + 3 * 3, 1);
    CHECK_EQ_INT(file_write(ROOT "/keep0.reg", s_a, (size_t)file_read(W1 "/r-1z-1.reg", s_a, sizeof s_a)), 1);
    CHECK_EQ_INT(file_write(ROOT "/keep1.reg", s_a, (size_t)file_read(W1 "/r0z-1.reg", s_a, sizeof s_a)), 1);
    CHECK_EQ_INT(file_write(ROOT "/keep2.reg", s_a, (size_t)file_read(W1 "/r-1z0.reg", s_a, sizeof s_a)), 1);
    world_set(&s_w, 1 * CHUNK_SIZE + 3, 101, 1 * CHUNK_SIZE + 3, BLOCK_DIRT);
    job_save();
    reg = file_read(W1 "/r0z0.reg", s_a, sizeof s_a);
    printf("save cost, one block (OPT-14 region %dx%d): %ld file ops, %lld bytes written "
           "(its region file %ld)\n", SAVE_REGION, SAVE_REGION, save_ops(), g_save_cost.wrote, reg);
    CHECK_EQ_INT(g_save_cost.wrote >= reg && g_save_cost.wrote <= reg + 4096, 1);
    CHECK_EQ_INT(same(ROOT "/keep0.reg", W1 "/r-1z-1.reg") && same(ROOT "/keep1.reg", W1 "/r0z-1.reg") &&
                 same(ROOT "/keep2.reg", W1 "/r-1z0.reg"), 1);
    reopen();
    CHECK_EQ_INT(save_chunk_read(&s_sw, &s_c, 1, 1) && s_c.blocks[101][3][3] == BLOCK_DIRT &&
                 s_c.blocks[100][7][5] == BLOCK_STONE, 1);
    world_set_store(&s_w, NULL);
    world_release(&s_w);
    save_world_close(&s_sw);
    /* A backup holds the region files as they are; one there only as .tmp
     * goes in as the file; restored, they read. */
    CHECK_EQ_INT(save_backup_make(ROOT, 1), 1);
    CHECK_EQ_INT(same(W1 "/r0z0.reg", B1 "/r0z0.reg") && same(W1 "/r-1z-1.reg", B1 "/r-1z-1.reg"), 1);
    CHECK_EQ_INT(rename(W1 "/r0z0.reg", W1 "/r0z0.reg.tmp"), 0);
    CHECK_EQ_INT(save_backup_make(ROOT, 1), 1);
    CHECK_EQ_INT(same(W1 "/r0z0.reg.tmp", B1 "/r0z0.reg") && file_read(B1 "/r0z0.reg.tmp", s_a, 4) < 0, 1);
    CHECK_EQ_INT(remove(W1 "/r0z0.reg.tmp"), 0);
    CHECK_EQ_INT(save_backup_restore(ROOT, 1), 1);
    reopen();
    CHECK_EQ_INT(save_chunk_read(&s_sw, &s_c, 1, 1) && s_c.blocks[101][3][3] == BLOCK_DIRT, 1);
    CHECK_EQ_INT(save_chunk_read(&s_sw, &s_c, -4, -4) && s_c.blocks[100][7][5] == BLOCK_STONE, 1);
    save_world_close(&s_sw);
}

void test_save_region2(void)
{
    test_fold();
    test_fold_cut();
    test_tmp_first();
    test_dirty();
}
