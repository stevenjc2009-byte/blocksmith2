#include "save.h"
#include "save_io.h"
#include "save_pend.h"
#include "save_prefs.h"
#include "save_region.h"

#include <dirent.h>
#include <stdio.h>
#include <string.h>

#ifdef _WIN32
#include <direct.h>
#define MAKE_DIR(p) _mkdir(p)
#else
#include <sys/stat.h>
#define MAKE_DIR(p) mkdir((p), 0777)
#endif

/* The SD card half of save.h: folders and files (the packing is in
 * save.c). */

/* One buffer for a chunk file, read or written (the game saves and loads
 * one file at a time). */
static uint8_t s_file[SAVE_CHUNK_FILE_MAX];

/* --- Files --- */

bool save_join(char out[SAVE_PATH_MAX], const char *a, const char *b)
{
    int n = snprintf(out, SAVE_PATH_MAX, "%s/%s", a, b);

    return n > 0 && n < SAVE_PATH_MAX;
}

static bool is_dir(const char *path)
{
    DIR *d = opendir(path);

    if (d == NULL)
        return false;
    closedir(d);
    return true;
}

/* Make path and every folder above it (mkdir failing because one is
 * already there is fine); true if path is a folder afterwards. */
bool save_make_dirs(const char *path)
{
    char part[SAVE_PATH_MAX];
    size_t i, n = strlen(path);

    if (n >= SAVE_PATH_MAX)
        return false;
    for (i = 1; i <= n; i++)
        if (path[i] == '/' || path[i] == '\0') {
            memcpy(part, path, i);
            part[i] = '\0';
            if (part[i - 1] != ':' && part[i - 1] != '/')
                MAKE_DIR(part);
        }
    return is_dir(path);
}

bool save_write_file(const char *path, const void *data, size_t n)
{
    char tmp[SAVE_PATH_MAX];
    FILE *f;
    bool ok;
    int len = snprintf(tmp, sizeof tmp, "%s.tmp", path);

    if (len <= 0 || len >= (int)sizeof tmp || save_op_fail())
        return false;
    g_save_cost.opens++;
    f = fopen(tmp, "wb");
    if (f == NULL)
        return false;
    ok = fwrite(data, 1, n, f) == n;
    ok = fclose(f) == 0 && ok;
    g_save_cost.wrote += (long long)n;
    if (!ok) {
        remove(tmp);
        return false;
    }
    g_save_cost.removes++;
    g_save_cost.renames++;
    remove(path);
    return rename(tmp, path) == 0;
}

/* Up to cap bytes of path into buf: how many, or -1 if it cannot be read
 * or holds more than cap. */
static long read_one(const char *path, uint8_t *buf, size_t cap)
{
    FILE *f = fopen(path, "rb");
    size_t n;

    g_save_cost.opens++;
    if (f == NULL)
        return -1;
    n = fread(buf, 1, cap, f);
    g_save_cost.read += (long long)n;
    if (n == cap && fgetc(f) != EOF)
        n = cap + 1; /* too big */
    fclose(f);
    return n > cap ? -1 : (long)n;
}

long save_read_file(const char *path, uint8_t *buf, size_t cap,
                    bool (*ok)(const uint8_t *buf, long n, void *arg), void *arg)
{
    char tmp[SAVE_PATH_MAX];
    long n = read_one(path, buf, cap);
    int len;

    if (n >= 0 && ok(buf, n, arg))
        return n;
    len = snprintf(tmp, sizeof tmp, "%s.tmp", path);
    if (len <= 0 || len >= (int)sizeof tmp)
        return -1;
    n = read_one(tmp, buf, cap);
    return n >= 0 && ok(buf, n, arg) ? n : -1;
}

bool save_root_make(const char *root)
{
    char worlds[SAVE_PATH_MAX];

    save_backup_recover(root); /* bugs-3: a backup or restore the power cut short */
    return save_make_dirs(root) && save_join(worlds, root, "worlds") && save_make_dirs(worlds);
}

bool save_world_dir(char out[SAVE_PATH_MAX], const char *root, int id)
{
    int n = snprintf(out, SAVE_PATH_MAX, "%s/worlds/%d", root, id);

    return n > 0 && n < SAVE_PATH_MAX;
}

bool save_backup_dir(char out[SAVE_PATH_MAX], const char *root, int id)
{
    int n = snprintf(out, SAVE_PATH_MAX, "%s/backups/%d", root, id);

    return n > 0 && n < SAVE_PATH_MAX;
}

int save_free_id(const char *root)
{
    char dir[SAVE_PATH_MAX], backup[SAVE_PATH_MAX];
    int id;

    for (id = 1; id <= SAVE_WORLDS_MAX; id++)
        if (save_world_dir(dir, root, id) && !is_dir(dir) && save_backup_dir(backup, root, id) &&
            !is_dir(backup))
            return id;
    return 0;
}

static bool info_ok(const uint8_t *buf, long n, void *arg)
{
    return n >= 0 && save_info_unpack(buf, (size_t)n, arg);
}

static bool read_info(const char *dir, SaveInfo *info)
{
    char path[SAVE_PATH_MAX];
    uint8_t buf[SAVE_INFO_SIZE];

    return save_join(path, dir, "world.dat") &&
           save_read_file(path, buf, sizeof buf, info_ok, info) >= 0;
}

bool save_world_info(const char *root, int id, SaveInfo *info)
{
    char dir[SAVE_PATH_MAX];

    return id >= 1 && id <= SAVE_WORLDS_MAX && save_world_dir(dir, root, id) && read_info(dir, info);
}

bool save_world_exists(const char *root, int id)
{
    char dir[SAVE_PATH_MAX];
    SaveInfo info;

    return id >= 1 && id <= SAVE_WORLDS_MAX && save_world_dir(dir, root, id) && read_info(dir, &info);
}

static bool store_load(void *ctx, Chunk *c, int cx, int cz)
{
    return save_chunk_read(ctx, c, cx, cz);
}

/* OPT-14b: held, not written: the next save writes it (save_pend.h). */
static bool store_save(void *ctx, const Chunk *c, int cx, int cz)
{
    return save_pend_put(ctx, s_file, save_chunk_pack(c, cx, cz, s_file), cx, cz);
}

bool save_world_open(SaveWorld *sw, const char *root, int id, bool make)
{
    char dir[SAVE_PATH_MAX];

    if (id < 1 || id > SAVE_WORLDS_MAX || !save_world_dir(dir, root, id)) {
        save_set_init(&sw->saved);
        save_set_init(&sw->legacy);
        save_set_init(&sw->regions);
        save_pend_init(&sw->pend);
        sw->chunks = NULL;
        return false;
    }
    return save_world_open_dir(sw, dir, id, make);
}

bool save_world_open_dir(SaveWorld *sw, const char *dir, int id, bool make)
{
    DIR *d;
    struct dirent *e;
    bool ok = true;
    int i;

    save_set_init(&sw->saved);
    save_set_init(&sw->legacy);
    save_set_init(&sw->regions);
    save_pend_init(&sw->pend);
    sw->id = id;
    sw->chunks = NULL;
    sw->store.load = store_load;
    sw->store.save = store_save;
    sw->store.ctx = sw;
    if (strlen(dir) >= SAVE_PATH_MAX)
        return false;
    memmove(sw->dir, dir, strlen(dir) + 1);
    if (make && !save_make_dirs(sw->dir))
        return false;
    g_save_cost.dirs++;
    d = opendir(sw->dir);
    if (d == NULL)
        return false;
    while (ok && (e = readdir(d)) != NULL) {
        int cx, cz;
        bool tmp;

        if (save_chunk_name_parse(e->d_name, &cx, &cz)) /* v0.3.1 (OPT-14) */
            ok = save_set_add(&sw->saved, cx, cz) && save_set_add(&sw->legacy, cx, cz);
        else if (save_region_name_parse(e->d_name, &cx, &cz, &tmp))
            ok = save_set_add(&sw->regions, cx, cz);
    }
    closedir(d);
    for (i = 0; ok && i < sw->regions.cap; i++)
        if (sw->regions.used[i]) {
            char path[SAVE_PATH_MAX], name[32];
            int rx = sw->regions.xz[2 * i], rz = sw->regions.xz[2 * i + 1];

            save_region_name(name, rx, rz);
            ok = save_join(path, sw->dir, name) && save_region_scan(path, rx, rz, &sw->saved);
        }
    if (!ok)
        save_world_close(sw);
    return ok;
}

void save_world_close(SaveWorld *sw)
{
    if (sw->chunks != NULL && sw->chunks != sw)
        save_world_close(sw->chunks);
    sw->chunks = NULL;
    save_pend_flush(sw); /* OPT-14b: what is still held (the game saves first) */
    save_pend_free(&sw->pend);
    save_set_free(&sw->saved);
    save_set_free(&sw->legacy);
    save_set_free(&sw->regions);
}

bool save_world_read(const SaveWorld *sw, SaveInfo *info)
{
    return read_info(sw->dir, info);
}

bool save_world_write(SaveWorld *sw, const SaveInfo *info)
{
    char path[SAVE_PATH_MAX];
    uint8_t buf[SAVE_INFO_SIZE];

    save_info_pack(info, buf);
    return save_join(path, sw->dir, "world.dat") && save_write_file(path, buf, sizeof buf);
}

typedef struct {
    int cx, cz;
    Chunk *c;
} ChunkWant;

/* A whole chunk file for the chunk wanted, its runs unpacked into it. */
static bool chunk_ok(const uint8_t *buf, long n, void *arg)
{
    const ChunkWant *want = arg;

    return save_chunk_unpack(buf, n, want->cx, want->cz, want->c);
}

static bool chunk_path(char out[SAVE_PATH_MAX], const SaveWorld *sw, int cx, int cz)
{
    char name[32];

    save_chunk_name(name, cx, cz);
    return save_join(out, sw->dir, name);
}

bool save_chunk_read(const SaveWorld *sw, Chunk *c, int cx, int cz)
{
    char path[SAVE_PATH_MAX];
    ChunkWant want;

    if (!save_set_has(&sw->saved, cx, cz))
        return false;
    if (save_pend_read(sw, c, cx, cz)) /* OPT-14b: put away since the last save */
        return true;
    if (save_set_has(&sw->regions, save_region_of(cx), save_region_of(cz)) &&
        save_region_path(path, sw->dir, cx, cz) && save_region_read(path, cx, cz, s_file, c))
        return true;
    /* Not in its region file: a v0.3.1 file of its own (OPT-14), if any. */
    if (!chunk_path(path, sw, cx, cz))
        return false;
    want.cx = cx;
    want.cz = cz;
    want.c = c;
    return save_read_file(path, s_file, sizeof s_file, chunk_ok, &want) >= 0;
}

bool save_chunk_write(SaveWorld *sw, const Chunk *c, int cx, int cz)
{
    char path[SAVE_PATH_MAX];
    SaveRegionNew nw;
    uint32_t legacy;

    nw.cx = cx;
    nw.cz = cz;
    nw.data = s_file;
    nw.n = save_chunk_pack(c, cx, cz, s_file);
    /* Noted before writing: a write cut short can still leave a good .tmp. */
    if (!save_region_path(path, sw->dir, cx, cz) || !save_region_claim(sw, cx, cz, &legacy))
        return false;
    legacy |= save_pend_legacy(sw, cx, cz);
    if (!save_region_write(path, save_region_of(cx), save_region_of(cz), &nw, 1, legacy))
        return false;
    save_pend_drop(sw, cx, cz); /* OPT-14b: an older one held must not be written over it */
    return true;
}

static bool settings_ok(const uint8_t *buf, long n, void *arg)
{
    return n >= 0 && save_settings_unpack(buf, (size_t)n, arg);
}

bool save_settings_read(const char *root, SaveSettings *s)
{
    char path[SAVE_PATH_MAX];
    uint8_t buf[SAVE_SETTINGS_SIZE];

    bool ok = save_join(path, root, "settings.dat") &&
              save_read_file(path, buf, sizeof buf, settings_ok, s) >= 0;

    save_prefs_read(root, s); /* v0.4.0: what came after settings.dat v7 */
    return ok;
}

bool save_settings_write(const char *root, const SaveSettings *s)
{
    char path[SAVE_PATH_MAX];
    uint8_t buf[SAVE_SETTINGS_SIZE];

    save_settings_pack(s, buf);
    return save_join(path, root, "settings.dat") && save_write_file(path, buf, sizeof buf) &&
           (!save_prefs_changed(s) || save_prefs_write(root, s)); /* v0.4.0 */
}
