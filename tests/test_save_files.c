#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <direct.h>
#define MAKE_DIR(p) _mkdir(p)
#define RM_DIR(p) _rmdir(p)
#else
#include <sys/stat.h>
#include <unistd.h>
#define MAKE_DIR(p) mkdir((p), 0777)
#define RM_DIR(p) rmdir(p)
#endif

#include "block.h"
#include "save.h"
#include "save_region.h"
#include "stream.h"
#include "terrain.h"
#include "test.h"
#include "world.h"

/* Row 2-04: saving and loading, the files half. The file tests work in a
 * folder of their own under build-host (wiped first), never on a real SD
 * card. The packing is tested in test_save.c. */

#define ROOT "build-host/savetest"

static Chunk s_a, s_b, s_c;
static SaveWorld s_sw;
static uint8_t s_filebuf[SAVE_CHUNK_HEAD + SAVE_RLE_MAX + 4 + 16];

static int chunks_equal(const Chunk *a, const Chunk *b)
{
    return memcmp(a->blocks, b->blocks, sizeof a->blocks) == 0;
}

/* --- files the tests look at and damage --- */

static int is_dir(const char *path)
{
    DIR *d = opendir(path);

    if (d == NULL)
        return 0;
    closedir(d);
    return 1;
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

static long file_read(const char *path, uint8_t *buf, size_t cap)
{
    FILE *f = fopen(path, "rb");
    size_t n;

    if (f == NULL)
        return -1;
    n = fread(buf, 1, cap, f);
    fclose(f);
    return (long)n;
}

static int file_write(const char *path, const uint8_t *buf, size_t n)
{
    FILE *f = fopen(path, "wb");
    int ok;

    if (f == NULL)
        return 0;
    ok = fwrite(buf, 1, n, f) == n;
    return fclose(f) == 0 && ok;
}

static int file_exists(const char *path)
{
    FILE *f = fopen(path, "rb");

    if (f == NULL)
        return 0;
    fclose(f);
    return 1;
}

/* --- files --- */

static void sample_info(SaveInfo *info)
{
    int k;

    info->seed = 0xDEADBEEFu;
    info->x = -1234.5f;
    info->y = 67.25f;
    info->z = 89012.125f;
    info->yaw = 5.5f;
    info->pitch = -1.25f;
    for (k = 0; k < HOTBAR_SLOTS; k++)
        info->hotbar[k] = (uint8_t)(k % BLOCK_COUNT);
    info->chosen = 8;
    info->daytime = 0.3125f;
    weather_init(&info->weather, info->seed);
    gamerules_new(&info->rules);
    memset(info->bag, BLOCK_AIR, sizeof info->bag); /* row 5-02 */
    for (k = 0; k < HOTBAR_SLOTS; k++) /* row 5-05: one in each filled slot */
        info->hotbar_count[k] = info->hotbar[k] != BLOCK_AIR;
    memset(info->bag_count, 0, sizeof info->bag_count);
    info->bed = 0; /* row 5-10 */
    info->bed_x = info->bed_y = info->bed_z = info->xp_level = info->xp_points = 0; /* sto-: xp */
    info->health = 20; /* row 5-04 */
    info->food = 20;
    info->hunger = 0.0f;
}

static int info_equal(const SaveInfo *a, const SaveInfo *b)
{
    return a->seed == b->seed && a->x == b->x && a->y == b->y && a->z == b->z &&
           a->yaw == b->yaw && a->pitch == b->pitch &&
           memcmp(a->hotbar, b->hotbar, sizeof a->hotbar) == 0 && a->chosen == b->chosen &&
           a->daytime == b->daytime;
}

static void chunk_path(char *out, int id, int cx, int cz) /* OPT-14: its region file */
{
    char name[32];
    save_region_name(name, save_region_of(cx), save_region_of(cz));
    snprintf(out, SAVE_PATH_MAX, ROOT "/worlds/%d/%s", id, name);
}

static void test_files(void)
{
    SaveInfo in, out;
    SaveSettings st = { 0 }, st2; /* overlap and speed are packed too */
    char path[SAVE_PATH_MAX], tmp[SAVE_PATH_MAX + 8];
    long n;

    wipe(ROOT);
    CHECK_EQ_INT(is_dir(ROOT), 0);
    CHECK_EQ_INT(save_root_make(ROOT), 1);
    CHECK_EQ_INT(is_dir(ROOT "/worlds"), 1);
    CHECK_EQ_INT(save_root_make(ROOT), 1); /* already there is fine */

    /* World numbers. */
    CHECK_EQ_INT(save_free_id(ROOT), 1);
    CHECK_EQ_INT(save_world_exists(ROOT, 1), 0);
    CHECK_EQ_INT(save_world_open(&s_sw, ROOT, 1, false), 0); /* no folder */
    CHECK_EQ_INT(save_world_open(&s_sw, ROOT, 1, true), 1);
    CHECK_EQ_INT(s_sw.id, 1);
    CHECK_EQ_INT(s_sw.saved.count, 0);
    CHECK_EQ_INT(save_free_id(ROOT), 2);
    CHECK_EQ_INT(save_world_exists(ROOT, 1), 0); /* a folder, no world.dat yet */
    CHECK_EQ_INT(save_world_open(&s_sw, ROOT, 0, true), 0);
    CHECK_EQ_INT(save_world_open(&s_sw, ROOT, SAVE_WORLDS_MAX + 1, true), 0);
    CHECK_EQ_INT(save_world_exists(ROOT, 0) || save_world_exists(ROOT, SAVE_WORLDS_MAX + 1), 0);
    CHECK_EQ_INT(save_world_open(&s_sw, ROOT, 1, false), 1);

    /* world.dat. */
    CHECK_EQ_INT(save_world_read(&s_sw, &out), 0);
    sample_info(&in);
    CHECK_EQ_INT(save_world_write(&s_sw, &in), 1);
    CHECK_EQ_INT(save_world_exists(ROOT, 1), 1);
    memset(&out, 0, sizeof out);
    CHECK_EQ_INT(save_world_read(&s_sw, &out), 1);
    CHECK_EQ_INT(info_equal(&in, &out), 1);
    CHECK_EQ_INT(file_exists(ROOT "/worlds/1/world.dat.tmp"), 0); /* renamed into place */
    in.seed = 99;
    CHECK_EQ_INT(save_world_write(&s_sw, &in), 1); /* over the old one */
    CHECK_EQ_INT(save_world_read(&s_sw, &out) && out.seed == 99, 1);
    /* A good world.dat in folder 0 and in the last folder: only the last
     * is a world. */
    n = file_read(ROOT "/worlds/1/world.dat", s_filebuf, sizeof s_filebuf);
    CHECK_EQ_INT((int)n, SAVE_INFO_SIZE);
    CHECK_EQ_INT(MAKE_DIR(ROOT "/worlds/0"), 0);
    CHECK_EQ_INT(file_write(ROOT "/worlds/0/world.dat", s_filebuf, (size_t)n), 1);
    CHECK_EQ_INT(save_world_exists(ROOT, 0), 0);
    snprintf(path, sizeof path, ROOT "/worlds/%d", SAVE_WORLDS_MAX);
    CHECK_EQ_INT(MAKE_DIR(path), 0);
    snprintf(tmp, sizeof tmp, ROOT "/worlds/%d/world.dat", SAVE_WORLDS_MAX);
    CHECK_EQ_INT(file_write(tmp, s_filebuf, (size_t)n), 1);
    CHECK_EQ_INT(save_world_exists(ROOT, SAVE_WORLDS_MAX), 1);
    wipe(ROOT "/worlds/0");
    wipe(path);
    /* One byte too many: not read. */
    s_filebuf[n] = 0;
    CHECK_EQ_INT(file_write(ROOT "/worlds/1/world.dat", s_filebuf, (size_t)n + 1), 1);
    CHECK_EQ_INT(save_world_read(&s_sw, &out) || save_world_exists(ROOT, 1), 0);
    CHECK_EQ_INT(file_write(ROOT "/worlds/1/world.dat", s_filebuf, (size_t)n), 1);
    CHECK_EQ_INT(save_world_read(&s_sw, &out) && out.seed == 99, 1);

    /* A chunk. */
    terrain_fill_chunk(&s_a, 2026, 3, -2);
    s_a.blocks[5][6][7] = BLOCK_AIR;
    s_a.blocks[120][0][15] = BLOCK_STONE;
    CHECK_EQ_INT(save_chunk_read(&s_sw, &s_b, 3, -2), 0);
    CHECK_EQ_INT(save_chunk_write(&s_sw, &s_a, 3, -2), 1);
    CHECK_EQ_INT(save_set_has(&s_sw.saved, 3, -2), 1);
    memset(s_b.blocks, 0x55, sizeof s_b.blocks);
    CHECK_EQ_INT(save_chunk_read(&s_sw, &s_b, 3, -2), 1);
    CHECK_EQ_INT(chunks_equal(&s_a, &s_b), 1);
    CHECK_EQ_INT(save_chunk_read(&s_sw, &s_b, 4, -2), 0);
    CHECK_EQ_INT(save_chunk_read(&s_sw, &s_b, -2, 3), 0);
    chunk_path(path, 1, 3, -2);
    CHECK_EQ_INT(file_exists(path), 1);
    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    CHECK_EQ_INT(file_exists(tmp), 0);

    /* Opened again: the chunk file is found by its name. */
    save_world_close(&s_sw);
    CHECK_EQ_INT(s_sw.saved.count, 0);
    save_world_close(&s_sw); /* twice is fine */
    CHECK_EQ_INT(save_world_open(&s_sw, ROOT, 1, false), 1);
    CHECK_EQ_INT(s_sw.saved.count, 1);
    CHECK_EQ_INT(save_set_has(&s_sw.saved, 3, -2), 1);
    memset(s_b.blocks, 0x55, sizeof s_b.blocks);
    CHECK_EQ_INT(save_chunk_read(&s_sw, &s_b, 3, -2), 1);
    CHECK_EQ_INT(chunks_equal(&s_a, &s_b), 1);

    /* A save cut short after the old file went: only <name>.tmp is left,
     * and it reads, before and after opening again. */
    terrain_fill_chunk(&s_c, 2026, 5, 5);
    s_c.blocks[1][1][1] = BLOCK_AIR;
    CHECK_EQ_INT(save_chunk_write(&s_sw, &s_c, 5, 5), 1);
    chunk_path(path, 1, 5, 5);
    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    CHECK_EQ_INT(rename(path, tmp), 0);
    memset(s_b.blocks, 0x55, sizeof s_b.blocks);
    CHECK_EQ_INT(save_chunk_read(&s_sw, &s_b, 5, 5), 1);
    CHECK_EQ_INT(chunks_equal(&s_c, &s_b), 1);
    save_world_close(&s_sw);
    CHECK_EQ_INT(save_world_open(&s_sw, ROOT, 1, false), 1);
    CHECK_EQ_INT(s_sw.saved.count, 2);
    memset(s_b.blocks, 0x55, sizeof s_b.blocks);
    CHECK_EQ_INT(save_chunk_read(&s_sw, &s_b, 5, 5), 1);
    CHECK_EQ_INT(chunks_equal(&s_c, &s_b), 1);
    /* Saved again: in place, the .tmp gone. */
    CHECK_EQ_INT(save_chunk_write(&s_sw, &s_c, 5, 5), 1);
    CHECK_EQ_INT(file_exists(path) && !file_exists(tmp), 1);

    /* A damaged file does not read (nothing to fall back on)... */
    chunk_path(path, 1, 3, -2);
    n = file_read(path, s_filebuf, sizeof s_filebuf);
    CHECK_EQ_INT(n > SAVE_CHUNK_HEAD + 4, 1);
    s_filebuf[n / 2] ^= 0x10;
    CHECK_EQ_INT(file_write(path, s_filebuf, (size_t)n), 1);
    CHECK_EQ_INT(save_chunk_read(&s_sw, &s_b, 3, -2), 0);
    /* ...unless a good <name>.tmp is there. */
    s_filebuf[n / 2] ^= 0x10;
    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    CHECK_EQ_INT(file_write(tmp, s_filebuf, (size_t)n), 1);
    memset(s_b.blocks, 0x55, sizeof s_b.blocks);
    CHECK_EQ_INT(save_chunk_read(&s_sw, &s_b, 3, -2), 1);
    CHECK_EQ_INT(chunks_equal(&s_a, &s_b), 1);
    remove(tmp);
    /* Cut short, or holding another chunk's blocks: no. */
    CHECK_EQ_INT(file_write(path, s_filebuf, (size_t)n / 2), 1);
    CHECK_EQ_INT(save_chunk_read(&s_sw, &s_b, 3, -2), 0);
    CHECK_EQ_INT(file_write(path, s_filebuf, (size_t)n), 1);
    CHECK_EQ_INT(save_chunk_read(&s_sw, &s_b, 3, -2), 1); /* (put back) */
    chunk_path(tmp, 1, 7, 7);
    CHECK_EQ_INT(file_write(tmp, s_filebuf, (size_t)n), 1); /* (3, -2)'s region as (7, 7)'s */
    save_world_close(&s_sw);
    CHECK_EQ_INT(save_world_open(&s_sw, ROOT, 1, false), 1);
    CHECK_EQ_INT(save_set_has(&s_sw.saved, 7, 7), 0); /* its head names another region */
    CHECK_EQ_INT(save_chunk_read(&s_sw, &s_b, 7, 7), 0);
    /* A byte too many: no. */
    s_filebuf[n] = 0;
    CHECK_EQ_INT(file_write(path, s_filebuf, (size_t)n + 1), 1);
    CHECK_EQ_INT(save_chunk_read(&s_sw, &s_b, 3, -2), 0);
    /* A good file the folder scan never saw (made behind the save's back)
     * is not looked for until the world is opened again. */
    n = (long)save_chunk_pack(&s_a, 8, 8, s_filebuf);
    snprintf(tmp, sizeof tmp, ROOT "/worlds/1/x8z8.chk"); /* as v0.3.1 kept it */
    CHECK_EQ_INT(file_write(tmp, s_filebuf, (size_t)n), 1);
    CHECK_EQ_INT(save_chunk_read(&s_sw, &s_b, 8, 8), 0);
    save_world_close(&s_sw);
    CHECK_EQ_INT(save_world_open(&s_sw, ROOT, 1, false), 1);
    memset(s_b.blocks, 0x55, sizeof s_b.blocks);
    CHECK_EQ_INT(save_chunk_read(&s_sw, &s_b, 8, 8), 1);
    CHECK_EQ_INT(chunks_equal(&s_a, &s_b), 1);

    /* world.dat damaged, its .tmp good. */
    n = file_read(ROOT "/worlds/1/world.dat", s_filebuf, sizeof s_filebuf);
    CHECK_EQ_INT((int)n, SAVE_INFO_SIZE);
    CHECK_EQ_INT(file_write(ROOT "/worlds/1/world.dat.tmp", s_filebuf, (size_t)n), 1);
    s_filebuf[20] ^= 1;
    CHECK_EQ_INT(file_write(ROOT "/worlds/1/world.dat", s_filebuf, (size_t)n), 1);
    CHECK_EQ_INT(save_world_read(&s_sw, &out) && out.seed == 99, 1);
    remove(ROOT "/worlds/1/world.dat.tmp");
    CHECK_EQ_INT(save_world_read(&s_sw, &out), 0);
    CHECK_EQ_INT(save_world_exists(ROOT, 1), 0);

    /* Another world keeps its own chunks. */
    CHECK_EQ_INT(save_free_id(ROOT), 2);
    save_world_close(&s_sw);
    CHECK_EQ_INT(save_world_open(&s_sw, ROOT, 2, true), 1);
    CHECK_EQ_INT(s_sw.saved.count, 0);
    CHECK_EQ_INT(save_chunk_read(&s_sw, &s_b, 5, 5), 0);
    CHECK_EQ_INT(save_free_id(ROOT), 3);
    CHECK_EQ_INT(MAKE_DIR(ROOT "/worlds/4"), 0);
    CHECK_EQ_INT(save_free_id(ROOT), 3); /* the lowest free number */
    save_world_close(&s_sw);

    /* settings.dat. */
    CHECK_EQ_INT(save_settings_read(ROOT, &st2), 0);
    st.view = 2;
    st.last = 4;
    st.music = 3;
    st.sound = 0;
    st.look = 9;
    st.fps = false, st.invert = true, st.camera = 1; /* row 7-08 */
    memcpy(st.keys, (const uint8_t[SAVE_KEY_ACTIONS]){ 2, 1, 3, 5, 0, 4, 9, 8, 10, 11 }, sizeof st.keys);
    CHECK_EQ_INT(save_settings_write(ROOT, &st), 1);
    st2.view = st2.last = -1;
    CHECK_EQ_INT(save_settings_read(ROOT, &st2), 1);
    CHECK_EQ_INT(st2.view == 2 && st2.last == 4, 1);
    CHECK_EQ_INT(st2.music == 3 && st2.sound == 0 && st2.look == 9, 1);
    CHECK_EQ_INT(!st2.fps && st2.invert && st2.camera == 1, 1);
    CHECK_EQ_INT(memcmp(st2.keys, st.keys, sizeof st.keys), 0);
    st.view = 5;
    CHECK_EQ_INT(save_settings_write(ROOT, &st), 1);
    CHECK_EQ_INT(save_settings_read(ROOT, &st2) && st2.view == 5, 1);
    n = file_read(ROOT "/settings.dat", s_filebuf, sizeof s_filebuf);
    CHECK_EQ_INT((int)n, SAVE_SETTINGS_SIZE);
    s_filebuf[8] ^= 3;
    CHECK_EQ_INT(file_write(ROOT "/settings.dat", s_filebuf, (size_t)n), 1);
    CHECK_EQ_INT(save_settings_read(ROOT, &st2), 0);

    /* A root that cannot be there (a file in the way). */
    CHECK_EQ_INT(file_write(ROOT "/afile", s_filebuf, 1), 1);
    CHECK_EQ_INT(save_root_make(ROOT "/afile/sub"), 0);
    wipe(ROOT);
}

/* Every world number used: the last one is still given, then none. Makes
 * SAVE_WORLDS_MAX - 1 empty folders (a few seconds). */
/* Row 5-01: save_world_info() reads world id's world.dat as
 * save_world_read() does, so the world list can show its game mode. */
static void test_world_info(void)
{
    SaveInfo in, out;
    long n;

    wipe(ROOT);
    CHECK_EQ_INT(save_root_make(ROOT), 1);
    CHECK_EQ_INT(save_world_info(ROOT, 1, &out), 0); /* no world */
    CHECK_EQ_INT(save_world_open(&s_sw, ROOT, 1, true), 1);
    CHECK_EQ_INT(save_world_info(ROOT, 1, &out), 0); /* a folder, no world.dat */
    sample_info(&in);
    in.rules.mode = GAMEMODE_CREATIVE;
    in.rules.death = DEATH_NORMAL;
    CHECK_EQ_INT(save_world_write(&s_sw, &in), 1);
    memset(&out, 0, sizeof out);
    CHECK_EQ_INT(save_world_info(ROOT, 1, &out), 1);
    CHECK_EQ_INT(info_equal(&in, &out), 1);
    CHECK_EQ_INT(out.rules.mode, GAMEMODE_CREATIVE);
    in.rules.mode = GAMEMODE_SURVIVAL;
    in.rules.death = DEATH_KEEP_ITEMS;
    CHECK_EQ_INT(save_world_write(&s_sw, &in), 1);
    CHECK_EQ_INT(save_world_info(ROOT, 1, &out), 1);
    CHECK_EQ_INT(out.rules.mode == GAMEMODE_SURVIVAL && out.rules.death == DEATH_KEEP_ITEMS, 1);
    /* Another world's number, numbers out of range, a world.dat a byte
     * too long: none read. */
    CHECK_EQ_INT(save_world_info(ROOT, 2, &out), 0);
    CHECK_EQ_INT(save_world_info(ROOT, 0, &out) || save_world_info(ROOT, SAVE_WORLDS_MAX + 1, &out),
                 0);
    n = file_read(ROOT "/worlds/1/world.dat", s_filebuf, sizeof s_filebuf);
    CHECK_EQ_INT((int)n, SAVE_INFO_SIZE);
    s_filebuf[n] = 0;
    CHECK_EQ_INT(file_write(ROOT "/worlds/1/world.dat", s_filebuf, (size_t)n + 1), 1);
    CHECK_EQ_INT(save_world_info(ROOT, 1, &out), 0);
    CHECK_EQ_INT(save_world_exists(ROOT, 1), 0);
    save_world_close(&s_sw);
    wipe(ROOT);
}

void test_save_files(void)
{
    test_files();
    test_world_info();
    test_save_free_id_full();
}
