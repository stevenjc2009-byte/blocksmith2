#include <dirent.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#ifdef _WIN32
#include <direct.h>
#define RM_DIR(p) _rmdir(p)
#else
#include <unistd.h>
#define RM_DIR(p) rmdir(p)
#endif

#include "block.h"
#include "gamemode.h"
#include "save.h"
#include "save_io.h"
#include "save_job.h"
#include "save_region.h"
#include "test.h"
#include "weather.h"
#include "world.h"

/* OPT-14: what a save costs the card, measured through the game's own save
 * calls (save_job_take/run/end, as savebg.c does) on a world of real
 * ground (world_gen_chunk()): files, file operations, bytes and PC time.
 * Printed for the report; the checks hold the gains. */

#define ROOT "build-host/savecost"
#define SIDE 16          /* chunks along each side, (-8 .. 7) */
#define CLUSTER 32768L   /* a FAT32 SD card's usual cluster */

static World s_w;
static SaveWorld s_sw;
static SaveJob s_job;
static Chunk s_c;

static double now_ms(void)
{
    struct timespec t;

    timespec_get(&t, TIME_UTC);
    return (double)t.tv_sec * 1000.0 + (double)t.tv_nsec / 1e6;
}

static void wipe(const char *path)
{
    DIR *d = opendir(path);
    struct dirent *e;
    char sub[1024];

    if (d == NULL) {
        remove(path);
        return;
    }
    while ((e = readdir(d)) != NULL) {
        if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0)
            continue;
        snprintf(sub, sizeof sub, "%s/%s", path, e->d_name);
        wipe(sub);
    }
    closedir(d);
    RM_DIR(path);
}

/* The files in dir: how many, their bytes, and the bytes they take on a
 * card with CLUSTER-byte clusters. */
static int dir_files(const char *dir, long *bytes, long *on_card)
{
    DIR *d = opendir(dir);
    struct dirent *e;
    char path[1024];
    int n = 0;

    *bytes = *on_card = 0;
    if (d == NULL)
        return 0;
    while ((e = readdir(d)) != NULL) {
        FILE *f;
        long size;

        snprintf(path, sizeof path, "%s/%s", dir, e->d_name);
        if (e->d_name[0] == '.' || (f = fopen(path, "rb")) == NULL)
            continue;
        fseek(f, 0, SEEK_END);
        size = ftell(f);
        fclose(f);
        n++;
        *bytes += size;
        *on_card += (size + CLUSTER - 1) / CLUSTER * CLUSTER;
    }
    closedir(d);
    return n;
}

static long ops(void)
{
    return g_save_cost.opens + g_save_cost.removes + g_save_cost.renames + g_save_cost.dirs;
}

/* One save as savebg_now() takes it: ms, and g_save_cost holds its cost. */
static double save_now(void)
{
    SaveInfo info;
    SaveSettings set = { .view = 3, .last = 1, .look = SAVE_LOOK_DEFAULT };
    double t;

    memset(&info, 0, sizeof info);
    info.seed = 2026;
    info.y = 80.0f;
    weather_init(&info.weather, 2026);
    gamerules_new(&info.rules);
    memset(&g_save_cost, 0, sizeof g_save_cost);
    t = now_ms();
    save_job_take(&s_job, &s_w, NULL, NULL, &s_sw, &info, ROOT, &set);
    CHECK_EQ_INT(save_job_run(&s_job), 1);
    CHECK_EQ_INT(save_job_end(&s_job, &s_w), 1);
    return now_ms() - t;
}

void test_save_cost(void)
{
    long bytes, on_card;
    double ms;
    int cx, cz, files, good = 0;

    wipe(ROOT);
    CHECK_EQ_INT(save_root_make(ROOT), 1);
    CHECK_EQ_INT(save_world_open(&s_sw, ROOT, 1, true), 1);
    world_init(&s_w, 2026);
    world_set_store(&s_w, &s_sw.store);
    for (cz = -SIDE / 2; cz < SIDE / 2; cz++)
        for (cx = -SIDE / 2; cx < SIDE / 2; cx++) {
            world_load(&s_w, cx, cz);
            world_set(&s_w, cx * CHUNK_SIZE + 5, 100, cz * CHUNK_SIZE + 7, BLOCK_STONE);
        }

    /* Every chunk changed: the first save of a world explored and built in. */
    ms = save_now();
    files = dir_files(s_sw.dir, &bytes, &on_card);
    printf("save cost, %d chunks: %d files, %ld bytes (%ld KB on a 32 KB-cluster card), "
           "%ld file ops, %lld bytes written, %.1f ms\n",
           SIDE * SIDE, files, bytes, on_card / 1024, ops(), g_save_cost.wrote, ms);
    /* v0.3.1: 258 files, 777 file ops. Now a region file per 16 chunks,
     * written once each (4 ops), and world.dat and settings.dat. */
    CHECK_EQ_INT(files <= SIDE * SIDE / SAVE_REGION_SLOTS + 4, 1);
    CHECK_EQ_INT(ops() <= (SIDE * SIDE / SAVE_REGION_SLOTS) * 4 + 3 * 3, 1);

    /* One block changed. */
    world_set(&s_w, 3, 101, 3, BLOCK_DIRT);
    ms = save_now();
    printf("save cost, one block: %ld file ops, %lld bytes written, %.2f ms\n", ops(),
           g_save_cost.wrote, ms);
    /* v0.3.1: 12 ops. Now one region file instead of one chunk file. */
    CHECK_EQ_INT(ops() <= 13, 1);

    /* Opened again and every chunk read back. */
    save_world_close(&s_sw);
    memset(&g_save_cost, 0, sizeof g_save_cost);
    ms = now_ms();
    CHECK_EQ_INT(save_world_open(&s_sw, ROOT, 1, false), 1);
    for (cz = -SIDE / 2; cz < SIDE / 2; cz++)
        for (cx = -SIDE / 2; cx < SIDE / 2; cx++)
            good += save_chunk_read(&s_sw, &s_c, cx, cz) &&
                    s_c.blocks[100][7][5] == BLOCK_STONE;
    ms = now_ms() - ms;
    CHECK_EQ_INT(good, SIDE * SIDE);
    CHECK_EQ_INT(save_chunk_read(&s_sw, &s_c, 0, 0) && s_c.blocks[101][3][3] == BLOCK_DIRT, 1);
    printf("save cost, load: %ld file ops, %lld bytes read, %.1f ms for %d chunks\n", ops(),
           g_save_cost.read, ms, SIDE * SIDE);

    /* A row of 4 changed chunks put away (walked off): held, not written
     * on the game's thread (OPT-14b); the next save writes their region
     * file once. A save with nothing changed after it: the other files. */
    for (cx = 0; cx < 4; cx++)
        world_set(&s_w, cx * CHUNK_SIZE + 2, 102, 2, BLOCK_DIRT);
    memset(&g_save_cost, 0, sizeof g_save_cost);
    ms = now_ms();
    for (cx = 0; cx < 4; cx++)
        world_unload(&s_w, cx, 0);
    ms = now_ms() - ms;
    CHECK_EQ_INT(s_w.lost, 0);
    printf("save cost, 4 changed chunks unloaded: %ld file ops, %lld bytes written, %.2f ms\n",
           ops(), g_save_cost.wrote, ms);
    CHECK_EQ_INT(ops() == 0 && g_save_cost.wrote == 0, 1);
    ms = save_now();
    printf("save cost, the save after: %ld file ops, %lld bytes written, %.2f ms\n", ops(),
           g_save_cost.wrote, ms);
    CHECK_EQ_INT(ops() <= 4 + 3 * 3, 1); /* the region file once, world.dat, boxes.dat, settings.dat */
    ms = save_now();
    printf("save cost, a save with nothing changed: %ld file ops, %lld bytes written, %.2f ms\n",
           ops(), g_save_cost.wrote, ms);
    save_world_close(&s_sw);
}
