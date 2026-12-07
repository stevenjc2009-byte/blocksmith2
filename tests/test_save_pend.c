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
#include "weather.h"
#include "world.h"

/* OPT-14b: a changed chunk put away while walking is held in memory, not
 * written to its region file on the game's thread; the next save writes
 * the held ones, one write per region file. */

#define ROOT "build-host/savepend"
#define W1 ROOT "/worlds/1"

static SaveWorld s_sw;
static World s_w;
static SaveJob s_job;
static int s_chunks; /* chunk files the last job_save() took */
static Chunk s_c;

static int file_exists(const char *path)
{
    FILE *f = fopen(path, "rb");

    if (f == NULL)
        return 0;
    fclose(f);
    return 1;
}

static long ops(void)
{
    return g_save_cost.opens + g_save_cost.removes + g_save_cost.renames;
}

static void start(void)
{
    wipe(ROOT);
    CHECK_EQ_INT(save_root_make(ROOT), 1);
    CHECK_EQ_INT(save_world_open(&s_sw, ROOT, 1, true), 1);
    world_init(&s_w, 2026);
    world_set_store(&s_w, &s_sw.store);
}

static void finish(void)
{
    world_set_store(&s_w, NULL);
    world_release(&s_w);
    save_world_close(&s_sw);
}

static void reopen(void)
{
    save_world_close(&s_sw);
    CHECK_EQ_INT(save_world_open(&s_sw, ROOT, 1, false), 1);
    world_set_store(&s_w, &s_sw.store);
}

/* Chunk (cx, cz) loaded and block (2 + k, 102, 2) of it set to b. */
static void edit(int cx, int cz, int k, int b)
{
    world_load(&s_w, cx, cz);
    world_set(&s_w, cx * CHUNK_SIZE + 2 + k, 102, cz * CHUNK_SIZE + 2, b);
}

/* Does the saved chunk (cx, cz) (held or in its file) have block b there? */
static int has(int cx, int cz, int k, int b)
{
    return save_chunk_read(&s_sw, &s_c, cx, cz) && s_c.blocks[102][2][2 + k] == b;
}

static bool job_save(void)
{
    SaveInfo info;
    SaveSettings set = { .view = 3, .last = 1, .look = SAVE_LOOK_DEFAULT };
    int i;

    memset(&info, 0, sizeof info);
    info.seed = 2026;
    info.y = 80.0f;
    weather_init(&info.weather, 2026);
    gamerules_new(&info.rules);
    save_job_take(&s_job, &s_w, NULL, NULL, &s_sw, &info, ROOT, &set);
    for (s_chunks = 0, i = 0; i < s_job.n; i++)
        s_chunks += s_job.file[i].chunk;
    save_job_run(&s_job);
    return save_job_end(&s_job, &s_w);
}

/* 4 changed chunks of one region put away: nothing on the card; walked
 * back to before a save, the edit is there; the save writes the region
 * file once; opened again, every edit is there. */
static void test_walk_back(void)
{
    int cx;

    start();
    for (cx = 0; cx < 4; cx++)
        edit(cx, 0, 0, BLOCK_DIRT);
    memset(&g_save_cost, 0, sizeof g_save_cost);
    for (cx = 0; cx < 4; cx++)
        world_unload(&s_w, cx, 0);
    CHECK_EQ_INT(s_w.lost, 0);
    printf("save cost, 4 changed chunks unloaded (held): %ld file ops, %lld bytes written\n", ops(),
           g_save_cost.wrote);
    CHECK_EQ_INT(ops() == 0 && g_save_cost.wrote == 0, 1);
    /* walked back before any save */
    world_load(&s_w, 1, 0);
    CHECK_EQ_INT(world_get(&s_w, CHUNK_SIZE + 2, 102, 2), BLOCK_DIRT);
    world_unload(&s_w, 1, 0);
    memset(&g_save_cost, 0, sizeof g_save_cost);
    CHECK_EQ_INT(job_save(), 1);
    printf("save cost, then the save: %ld file ops, %lld bytes written\n", ops(), g_save_cost.wrote);
    /* the region file once (4), world.dat, boxes.dat, settings.dat (3 each) */
    CHECK_EQ_INT(ops() <= 4 + 3 * 3, 1);
    reopen();
    CHECK_EQ_INT(has(0, 0, 0, BLOCK_DIRT) && has(1, 0, 0, BLOCK_DIRT) && has(2, 0, 0, BLOCK_DIRT) &&
                 has(3, 0, 0, BLOCK_DIRT), 1);
    finish();
}

/* Put away, closed with no save (the game always saves first; this is the
 * net under that): the edit is written as the folder closes. */
static void test_close_held(void)
{
    start();
    edit(5, 5, 0, BLOCK_STONE);
    world_unload(&s_w, 5, 5);
    reopen();
    CHECK_EQ_INT(has(5, 5, 0, BLOCK_STONE), 1);
    finish();
}

/* Put away, walked back and changed again, then saved: both edits. And
 * put away again after that: the newest is what is held and saved. */
static void test_again_held(void)
{
    start();
    edit(2, 2, 0, BLOCK_DIRT);
    world_unload(&s_w, 2, 2);
    edit(2, 2, 1, BLOCK_STONE);
    CHECK_EQ_INT(job_save(), 1);
    CHECK_EQ_INT(s_chunks, 1); /* the loaded one, newer; the held copy given up */
    reopen();
    CHECK_EQ_INT(has(2, 2, 0, BLOCK_DIRT) && has(2, 2, 1, BLOCK_STONE), 1);
    world_unload(&s_w, 2, 2);
    edit(2, 2, 2, BLOCK_DIRT);
    world_unload(&s_w, 2, 2);
    edit(2, 2, 3, BLOCK_DIRT);
    world_unload(&s_w, 2, 2);
    CHECK_EQ_INT(has(2, 2, 2, BLOCK_DIRT) && has(2, 2, 3, BLOCK_DIRT), 1);
    CHECK_EQ_INT(job_save(), 1);
    reopen();
    CHECK_EQ_INT(has(2, 2, 0, BLOCK_DIRT) && has(2, 2, 1, BLOCK_STONE) && has(2, 2, 2, BLOCK_DIRT) &&
                 has(2, 2, 3, BLOCK_DIRT), 1);
    finish();
}

/* A save that fails (card full) keeps what was held: still read, and the
 * next save writes it. */
static void test_fail_held(void)
{
    start();
    edit(9, 9, 0, BLOCK_DIRT);
    world_unload(&s_w, 9, 9);
    save_fail_reset();
    g_save_fail_after = 0;
    CHECK_EQ_INT(job_save(), 0);
    g_save_fail_after = -1;
    CHECK_EQ_INT(has(9, 9, 0, BLOCK_DIRT), 1);
    world_load(&s_w, 9, 9);
    CHECK_EQ_INT(world_get(&s_w, 9 * CHUNK_SIZE + 2, 102, 9 * CHUNK_SIZE + 2), BLOCK_DIRT);
    world_unload(&s_w, 9, 9);
    CHECK_EQ_INT(job_save(), 1);
    reopen();
    CHECK_EQ_INT(has(9, 9, 0, BLOCK_DIRT), 1);
    finish();
}

/* 100 changed chunks over 9 region files put away with no save: never
 * more than the cap held (the region with the most written to make room);
 * the soft cap asks for a save; all 100 edits there, then and reopened. */
static void test_cap_held(void)
{
    int cx, cz, all = 1, over = 0, due = 0;

    start();
    for (cz = 0; cz < 10; cz++)
        for (cx = 0; cx < 10; cx++) {
            edit(cx, cz, 0, BLOCK_DIRT);
            world_unload(&s_w, cx, cz);
            over |= s_sw.pend.n > SAVE_PEND_MAX || s_sw.pend.bytes > SAVE_PEND_HARD;
            due |= save_pend_due(&s_sw);
        }
    CHECK_EQ_INT(s_w.lost, 0);
    CHECK_EQ_INT(over, 0);
    CHECK_EQ_INT(s_sw.pend.n > 0 && s_sw.pend.n <= SAVE_PEND_MAX, 1);
    CHECK_EQ_INT(due, 1);
    CHECK_EQ_INT(file_exists(W1 "/r0z0.reg"), 1); /* written to make room */
    for (cz = 0; cz < 10; cz++)
        for (cx = 0; cx < 10; cx++)
            all &= has(cx, cz, 0, BLOCK_DIRT);
    CHECK_EQ_INT(all, 1);
    CHECK_EQ_INT(job_save(), 1);
    CHECK_EQ_INT(s_sw.pend.n == 0 && !save_pend_due(&s_sw), 1);
    reopen();
    for (cz = 0; cz < 10; cz++)
        for (cx = 0; cx < 10; cx++)
            all &= has(cx, cz, 0, BLOCK_DIRT);
    CHECK_EQ_INT(all, 1);
    finish();
}

/* Big chunk files: the bytes held never pass the hard cap, and past the
 * soft one a save is asked for. */
static void test_bytes_held(void)
{
    static uint8_t big[30000];
    int i, over = 0;

    start();
    memset(big, 7, sizeof big);
    CHECK_EQ_INT(save_pend_due(&s_sw), 0);
    for (i = 0; i < 12; i++) {
        CHECK_EQ_INT(save_pend_put(&s_sw, big, sizeof big, i * SAVE_REGION, 40), 1);
        over |= s_sw.pend.bytes > SAVE_PEND_HARD;
    }
    CHECK_EQ_INT(over, 0);
    CHECK_EQ_INT(s_sw.pend.n < 12, 1);
    CHECK_EQ_INT(save_pend_due(&s_sw), 1);
    /* The card full: nothing can be written to make room; still never past it. */
    save_fail_reset();
    g_save_fail_after = 0;
    for (i = 0; i < 6; i++) {
        over |= !save_pend_put(&s_sw, big, sizeof big, i * SAVE_REGION, 80) && 0;
        over |= s_sw.pend.bytes > SAVE_PEND_HARD;
    }
    CHECK_EQ_INT(save_pend_put(&s_sw, big, sizeof big, 0, 120), 0);
    g_save_fail_after = -1;
    CHECK_EQ_INT(over, 0);
    save_pend_free(&s_sw.pend); /* (not chunk files: not written) */
    finish();
}

/* Held, then a newer copy written straight to the file: the held one is
 * given up, so it never writes over the newer at the next save or close. */
static void test_newer_written(void)
{
    start();
    edit(6, 6, 0, BLOCK_DIRT);
    world_unload(&s_w, 6, 6);
    CHECK_EQ_INT(s_sw.pend.n, 1);
    world_load(&s_w, 6, 6);
    world_set(&s_w, 6 * CHUNK_SIZE + 3, 102, 6 * CHUNK_SIZE + 2, BLOCK_STONE);
    CHECK_EQ_INT(save_chunk_write(&s_sw, world_chunk(&s_w, 6, 6), 6, 6), 1);
    CHECK_EQ_INT(s_sw.pend.n, 0);
    reopen(); /* closed with it still loaded: the close writes what is held */
    CHECK_EQ_INT(has(6, 6, 0, BLOCK_DIRT) && has(6, 6, 1, BLOCK_STONE), 1);
    finish();
}

void test_save_pend(void)
{
    test_walk_back();
    test_close_held();
    test_again_held();
    test_fail_held();
    test_cap_held();
    test_bytes_held();
    test_newer_written();
}
