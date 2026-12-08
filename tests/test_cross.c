#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "block.h"
#include "save.h"
#include "save_io.h"
#include "save_job.h"
#include "save_leave.h"
#include "save_region.h"
#include "save_signs.h"
#include "stream.h"
#include "test.h"
#include "test_backup_files.h"
#include "under.h"
#include "under_link.h"
#include "world.h"
#include "world_coords.h"

/* cross- (12-02): the world left by rift saved on the save thread
 * (save_leave.h). The thread is modelled: the job waits in s_pending and
 * runs when something waits for it (bgjob_wait(), as the game's store and
 * savebg_leave() do), so what is on disk at each moment is exact. Also
 * the crossing's parts timed on a real generated world (printed). */

#define ROOT_A "build-host/cross-a" /* left with a save on the spot, as before */
#define ROOT_B "build-host/cross-b" /* left with a job */
#define FILE_CAP (SAVE_CHUNK_FILE_MAX + 64)
#define EDITS 40

static World s_w;
static SaveWorld s_sw;
static SaveJob s_job;
static SaveJobStore s_hz;
static bool s_pending; /* the job is taken, not yet written */
static unsigned char s_fa[FILE_CAP], s_fb[FILE_CAP];

static double now_ms(void)
{
    struct timespec t;

    timespec_get(&t, TIME_UTC);
    return (double)t.tv_sec * 1000.0 + (double)t.tv_nsec / 1e6;
}

/* bgjob_wait() with savebg.c's collect: the job written, retried, freed. */
static void model_wait(void)
{
    if (!s_pending)
        return;
    s_pending = false;
    save_job_run(&s_job);
    save_leave_end(&s_job);
}

static void rebind(void)
{
    SaveWorld *here = save_here(&s_sw);

    save_job_store_init(&s_hz, &here->store, &here->saved, model_wait);
    world_set_store(&s_w, &s_hz.store);
}

static UnderGate s_home = { { 0, 70, 0 }, 0 };

/* A world above with the 9 x 9 chunks round the origin loaded, EDITS of
 * them changed, a rift built at s_home. */
static void make(const char *root)
{
    int cx, cz, n = 0;

    wipe(root);
    under_reset();
    world_release(&s_w);
    CHECK_EQ_INT(save_root_make(root), 1);
    CHECK_EQ_INT(save_world_open(&s_sw, root, 1, true), 1);
    world_init(&s_w, 2026u);
    CHECK_EQ_INT(under_open(&s_w, &s_sw), 1);
    rebind();
    for (cz = -4; cz <= 4; cz++)
        for (cx = -4; cx <= 4; cx++)
            world_load(&s_w, cx, cz);
    under_gate_build(&s_w, &s_home);
    for (cz = -4; cz <= 4 && n < EDITS; cz++)
        for (cx = -4; cx <= 4 && n < EDITS; cx++, n++)
            world_set(&s_w, cx * CHUNK_SIZE + 3, 5, cz * CHUNK_SIZE + 4, BLOCK_GLASS);
}

/* The leave as it was: packed and written on the spot. */
static void leave_old(void)
{
    s_job.n = 0;
    s_job.failed = 0;
    save_job_take_dim(&s_job, &s_w, NULL, NULL, save_here(&s_sw));
    save_signs_job_add(&s_job, &s_w.signs, save_here(&s_sw));
    save_job_run(&s_job);
    save_job_end(&s_job, &s_w);
}

static void leave_new(void)
{
    save_leave_take(&s_job, &s_w, NULL, NULL, save_here(&s_sw));
    s_pending = true;
}

/* The crossing's other parts: the far world switched to and arrived in. */
static void go(float pos[3], double *t_sw, double *t_arr)
{
    UnderGate g;
    double a;
    bool up = s_w.dim == UNDER_OVER;

    CHECK_EQ_INT(under_gate_at(&s_w, up ? 1.0f : (float)under_link()->pair[UNDER_BELOW].below.at[0] + 1.0f,
                               up ? 70.0f : (float)under_link()->pair[UNDER_BELOW].below.at[1],
                               up ? 0.5f : (float)under_link()->pair[UNDER_BELOW].below.at[2] + 0.5f, &g), 1);
    a = now_ms();
    CHECK_EQ_INT(under_switch(&s_w, &s_sw, up ? UNDER_BELOW : UNDER_OVER), 1);
    *t_sw = now_ms() - a;
    rebind();
    a = now_ms();
    under_arrive(&s_w, &g, pos);
    *t_arr = now_ms() - a;
}

static long read_all(const char *path, unsigned char *buf)
{
    FILE *f = fopen(path, "rb");
    size_t n;

    if (f == NULL)
        return -1;
    n = fread(buf, 1, FILE_CAP, f);
    fclose(f);
    return (long)n;
}

/* Name for name, byte for byte: how many files, or -1. */
static int same_files(const char *a, const char *b)
{
    DIR *d = opendir(a);
    struct dirent *e;
    char pa[512], pb[512];
    int n = 0, nb = 0;

    if (d == NULL)
        return -1;
    while ((e = readdir(d)) != NULL) {
        long la, lb;

        if (e->d_name[0] == '.' || strstr(e->d_name, "under") != NULL)
            continue;
        snprintf(pa, sizeof pa, "%s/%s", a, e->d_name);
        snprintf(pb, sizeof pb, "%s/%s", b, e->d_name);
        la = read_all(pa, s_fa);
        lb = read_all(pb, s_fb);
        if (la < 0 || la != lb || memcmp(s_fa, s_fb, (size_t)la) != 0) {
            closedir(d);
            return -1;
        }
        n++;
    }
    closedir(d);
    d = opendir(b);
    if (d == NULL)
        return -1;
    while ((e = readdir(d)) != NULL)
        nb += e->d_name[0] != '.' && strstr(e->d_name, "under") == NULL;
    closedir(d);
    return nb == n ? n : -1;
}

static bool solid_under(const World *w, const float pos[3])
{
    return block_solid(world_get(w, (int)pos[0], (int)pos[1] - 1, (int)pos[2])) ||
           block_solid(world_get(w, (int)(pos[0] - 0.5f), (int)pos[1] - 1, (int)(pos[2] - 0.5f)));
}

/* The save of the world left is complete and identical to a save on the
 * spot; nothing is written before the thread runs, all of it after. */
static void same_as_sync(void)
{
    char da[SAVE_PATH_MAX], db[SAVE_PATH_MAX];
    float pos[3];
    double t1, t2;

    make(ROOT_A);
    snprintf(da, sizeof da, "%s", s_sw.dir);
    leave_old();
    go(pos, &t1, &t2);
    save_world_close(&s_sw);

    make(ROOT_B);
    snprintf(db, sizeof db, "%s", s_sw.dir);
    leave_new();
    CHECK_EQ_INT(read_all(s_job.file[0].path, s_fa), -1); /* taken, not on the card yet */
    CHECK_EQ_INT(s_job.n >= EDITS, 1);
    go(pos, &t1, &t2);
    CHECK_EQ_INT(s_pending, 1); /* the crossing itself never waited for it */
    model_wait();
    CHECK_EQ_INT(same_files(da, db) >= 4, 1); /* OPT-14: the edits' 4 region files, and more */
    CHECK_EQ_INT(s_job.n, 0);
    save_world_close(&s_sw);
}

/* Down, then straight back up while the job is still unwritten: the world
 * above reads whole, edits and all, and the ground under the player is
 * solid on arrival both ways. */
static void back_during_save(void)
{
    float pos[3];
    double t1, t2;
    int cx, cz, n = 0, got = 0;

    make(ROOT_B);
    leave_new();
    go(pos, &t1, &t2); /* down */
    CHECK_EQ_INT(s_w.dim, UNDER_BELOW);
    CHECK_EQ_INT(solid_under(&s_w, pos), 1);
    CHECK_EQ_INT(s_pending, 1);
    /* The way back: savebg_leave() waits for the job first, then packs. */
    model_wait();
    leave_new();
    go(pos, &t1, &t2); /* up */
    CHECK_EQ_INT(s_w.dim, UNDER_OVER);
    CHECK_EQ_INT(solid_under(&s_w, pos), 1);
    for (cz = -4; cz <= 4; cz++) /* the stream loads the rest, from the card */
        for (cx = -4; cx <= 4; cx++)
            world_load(&s_w, cx, cz);
    for (cz = -4; cz <= 4 && n < EDITS; cz++)
        for (cx = -4; cx <= 4 && n < EDITS; cx++, n++)
            got += world_get(&s_w, cx * CHUNK_SIZE + 3, 5, cz * CHUNK_SIZE + 4) == BLOCK_GLASS;
    CHECK_EQ_INT(got, EDITS);
    /* A chunk loaded from the card while a job is still unwritten waits
     * for it (the store's wait), and reads it whole. */
    model_wait();
    world_set(&s_w, 5, 6, 7, BLOCK_DIRT); /* chunk (0, 0) changed */
    leave_new();                          /* a job holding it */
    world_unload(&s_w, 0, 0);             /* unchanged now: not saved again */
    CHECK_EQ_INT(s_pending, 1);
    world_load(&s_w, 0, 0);               /* its file is in the saved set: waits */
    CHECK_EQ_INT(s_pending, 0);
    CHECK_EQ_INT(world_get(&s_w, 5, 6, 7), BLOCK_DIRT);
    save_world_close(&s_sw);
}

/* A chunk file the thread could not write is written again on the game's
 * thread from the job's own bytes; one that still cannot be leaves the
 * save failed, and marks no slot of the world now loaded (its chunk of the
 * same coordinates is another world's). */
static void leave_retry(void)
{
    char late[SAVE_PATH_MAX - 16], never[SAVE_PATH_MAX - 16];
    float pos[3];
    double t1, t2;
    long want;
    int k, a = -1, b = -1;

    make(ROOT_B);
    leave_new();
    for (k = 0; k < s_job.n; k++)
        if (s_job.file[k].chunk && a < 0)
            a = k;
        else if (s_job.file[k].chunk && b < 0)
            b = k;
    CHECK_EQ_INT(a >= 0 && b >= 0, 1);
    snprintf(late, sizeof late, "%s/late", ROOT_B);
    snprintf(never, sizeof never, "%s/never/x.chk", ROOT_B);
    snprintf(s_job.file[a].path, sizeof s_job.file[a].path, "%s/x.chk", late); /* no folder yet */
    snprintf(s_job.file[b].path, sizeof s_job.file[b].path, "%s", never);
    s_job.file[b].cx = 1; /* a chunk the arrival below loads too, and does not change */
    s_job.file[b].cz = 1;
    want = (long)s_job.file[a].n + SAVE_REGION_HEAD; /* OPT-14: a region file of it alone */
    go(pos, &t1, &t2);
    save_job_run(&s_job);
    CHECK_EQ_INT(s_job.file[a].written || s_job.file[b].written, 0);
    CHECK_EQ_INT(MAKE_DIR(late), 0);
    s_pending = false;
    CHECK_EQ_INT(save_leave_end(&s_job), 0); /* b is still unwritable */
    CHECK_EQ_INT(file_read(s_job.file[a].path, s_fa, FILE_CAP) == want, 1);
    CHECK_EQ_INT(world_chunk_changed(&s_w, 1, 1), 0); /* the failed (1, 1) was the other world's */
    CHECK_EQ_INT(s_job.n, 0);
    save_world_close(&s_sw);
}

static bool s_meshed[WORLD_SLOTS][WORLD_SLOTS];

/* Stream jobs as meshes_stream() runs them (nearest first, stream.h), at
 * most n: how many ran before the chunk (pcx, pcz) was meshed, or n + 1. */
static int jobs_to_floor(int pcx, int pcz, int n)
{
    StreamJob job;
    int k;

    memset(s_meshed, 0, sizeof s_meshed);
    for (k = 0; k < n; k++) {
        if (!stream_next(&s_w, s_meshed, pcx, pcz, 2, &job))
            break;
        if (job.kind == STREAM_LOAD)
            world_load(&s_w, job.cx, job.cz);
        else
            s_meshed[world_slot(job.cz)][world_slot(job.cx)] = true;
        if (s_meshed[world_slot(pcz)][world_slot(pcx)])
            return k + 1;
    }
    return n + 1;
}

/* The ground under the player is meshed within UNDER_ARRIVE_JOBS jobs, at
 * every spot in a chunk the rift can stand (the bottom row is a block over
 * on x or z, maybe into the next chunk), going down and coming up. */
static void arrive_ground(void)
{
    static const int at[][3] = { { 0, 0, 0 }, { 15, 0, 0 }, { 0, 0, 1 }, { 5, 15, 1 }, { 15, 15, 0 }, { 7, 8, 1 } };
    int k, worst = 0;

    for (k = 0; k < (int)(sizeof at / sizeof at[0]); k++) {
        UnderGate home = { { at[k][0], 70, at[k][1] }, at[k][2] }, g;
        float pos[3];
        int j, side;

        for (side = 0; side < 2; side++) {
            under_reset();
            world_release(&s_w);
            test_world_cleared(&s_w);
            under_gate_build(&s_w, &home);
            g = home;
            CHECK_EQ_INT(under_switch(&s_w, NULL, UNDER_BELOW), 1);
            under_arrive(&s_w, &g, pos); /* down (side 0) */
            if (side == 1) {
                UnderGate back = under_link()->pair[UNDER_BELOW].below;

                CHECK_EQ_INT(under_switch(&s_w, NULL, UNDER_OVER), 1);
                under_arrive(&s_w, &back, pos); /* and up */
            }
            j = jobs_to_floor(block_to_chunk((int)pos[0]), block_to_chunk((int)pos[2]), UNDER_ARRIVE_JOBS);
            CHECK_EQ_INT(j <= UNDER_ARRIVE_JOBS, 1);
            CHECK_EQ_INT(s_meshed[world_slot(block_to_chunk((int)pos[2]))][world_slot(block_to_chunk((int)pos[0]))], 1);
            if (j > worst)
                worst = j;
        }
    }
    printf("cross probe, jobs until the chunk under the player is meshed: worst %d (budget %d)\n", worst,
           UNDER_ARRIVE_JOBS);
}

/* The parts of a crossing on this world (ms; the card here is not the
 * 3DS's: only the split between parts carries over). */
static void timing(void)
{
    float pos[3];
    double a, pack, wr, sw_d, ar_d, sw_u, ar_u;
    static SaveJob probe;

    make(ROOT_A);
    a = now_ms();
    save_leave_take(&probe, &s_w, NULL, NULL, save_here(&s_sw));
    pack = now_ms() - a;
    a = now_ms();
    save_job_run(&probe);
    wr = now_ms() - a;
    save_leave_end(&probe);
    go(pos, &sw_d, &ar_d);
    printf("cross probe, down: pack %.1f ms, write %.1f ms, switch %.1f ms, arrive %.1f ms\n", pack, wr,
           sw_d, ar_d);
    a = now_ms();
    save_leave_take(&probe, &s_w, NULL, NULL, save_here(&s_sw));
    pack = now_ms() - a;
    a = now_ms();
    save_job_run(&probe);
    wr = now_ms() - a;
    save_leave_end(&probe);
    go(pos, &sw_u, &ar_u);
    printf("cross probe, up:   pack %.1f ms, write %.1f ms, switch %.1f ms, arrive %.1f ms\n", pack, wr,
           sw_u, ar_u);
    save_world_close(&s_sw);
}

void test_cross(void)
{
    same_as_sync();
    back_during_save();
    leave_retry();
    arrive_ground();
    timing();
}
