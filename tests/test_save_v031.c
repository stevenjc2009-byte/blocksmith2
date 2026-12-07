#include <dirent.h>
#include <stdio.h>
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
#include "chunk_state.h"
#include "save.h"
#include "save_io.h"
#include "test.h"

/* OPT-14: a world saved by v0.3.1, one file per chunk, written by that
 * version's own writer (tests/fixtures/v031: worlds/1 with a chunk left only
 * as .chk.tmp and an under/ folder, and the backup it made of it), still
 * loads, every chunk as it was saved, and keeps loading once saved in. */

#define FIX "tests/fixtures/v031"
#define ROOT "build-host/savev031"

typedef struct {
    int cx, cz;
    uint32_t crc; /* save_crc32() of its blocks as saved */
    int shaped;   /* a door at (6, 90, 5) with state 3 */
} Saved;

static const Saved s_top[] = {
    {0, 0, 0xB5E7C02Du, 0},  {-1, -1, 0x4A14A390u, 1}, {-9, 8, 0xD1B14B1Du, 0},
    {3, -2, 0x7FE19083u, 1}, {7, 7, 0x9A2CA43Cu, 0},   {-8, -9, 0x359CDB46u, 0},
    {5, 0, 0x8F377CF2u, 0}, /* only x5z0.chk.tmp: a save cut short */
};
static const Saved s_under[] = {{2, 2, 0x1968A21Fu, 1}, {-3, 0, 0xCCDBD97Fu, 0}};

static SaveWorld s_sw, s_un;
static Chunk s_c;
static uint8_t s_buf[SAVE_CHUNK_FILE_MAX];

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

/* from's files and folders, byte for byte, into to (made). */
static int copy_tree(const char *from, const char *to)
{
    DIR *d = opendir(from);
    struct dirent *e;
    char a[512], b[512];
    int ok = 1;

    if (d == NULL)
        return 0;
    MAKE_DIR(to);
    while ((e = readdir(d)) != NULL) {
        FILE *f, *g;
        size_t n;
        DIR *sub;

        if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0)
            continue;
        snprintf(a, sizeof a, "%s/%s", from, e->d_name);
        snprintf(b, sizeof b, "%s/%s", to, e->d_name);
        if ((sub = opendir(a)) != NULL) {
            closedir(sub);
            ok = copy_tree(a, b) && ok;
            continue;
        }
        f = fopen(a, "rb");
        g = fopen(b, "wb");
        if (f == NULL || g == NULL)
            ok = 0;
        else
            while ((n = fread(s_buf, 1, sizeof s_buf, f)) > 0)
                ok = fwrite(s_buf, 1, n, g) == n && ok;
        if (f != NULL)
            fclose(f);
        if (g != NULL)
            ok = fclose(g) == 0 && ok;
    }
    closedir(d);
    return ok;
}

/* Does sw hold chunk s just as v0.3.1 saved it? */
static int reads(const SaveWorld *sw, const Saved *s)
{
    if (!save_chunk_read(sw, &s_c, s->cx, s->cz))
        return 0;
    if (save_crc32(s_c.blocks, sizeof s_c.blocks) != s->crc)
        return 0;
    return s->shaped ? chunk_state(&s_c, 6, 90, 5) == 3 && s_c.state_n == 1 : s_c.state_n == 0;
}

static int all_read(const SaveWorld *sw, const Saved *list, int n, int skip)
{
    int i, good = 0;

    for (i = 0; i < n; i++)
        good += i == skip || reads(sw, &list[i]);
    return good;
}

static void open_under(void)
{
    char dir[SAVE_PATH_MAX];

    CHECK_EQ_INT(save_join(dir, s_sw.dir, "under"), 1);
    CHECK_EQ_INT(save_world_open_dir(&s_un, dir, 1, false), 1);
}

void test_save_v031(void)
{
    const int top = (int)(sizeof s_top / sizeof s_top[0]);
    const int under = (int)(sizeof s_under / sizeof s_under[0]);
    int i;

    wipe(ROOT);
    CHECK_EQ_INT(copy_tree(FIX, ROOT), 1);
    CHECK_EQ_INT(save_world_exists(ROOT, 1), 1);

    /* Opened as v0.3.1 left it: every chunk, the .tmp-only one too. */
    CHECK_EQ_INT(save_world_open(&s_sw, ROOT, 1, false), 1);
    CHECK_EQ_INT(s_sw.saved.count, top);
    CHECK_EQ_INT(all_read(&s_sw, s_top, top, -1), top);
    CHECK_EQ_INT(save_chunk_read(&s_sw, &s_c, 1, 0), 0); /* never saved */
    open_under();
    CHECK_EQ_INT(s_un.saved.count, under);
    CHECK_EQ_INT(all_read(&s_un, s_under, under, -1), under);

    /* Saved in by this version: one old chunk changed, a new one beside it,
     * one below; every other old chunk still reads, opened again too. */
    CHECK_EQ_INT(save_chunk_read(&s_sw, &s_c, 0, 0), 1);
    s_c.blocks[110][1][1] = BLOCK_GLASS;
    CHECK_EQ_INT(save_chunk_write(&s_sw, &s_c, 0, 0), 1);
    s_c.blocks[110][1][2] = BLOCK_GLASS;
    CHECK_EQ_INT(save_chunk_write(&s_sw, &s_c, 1, 0), 1);
    CHECK_EQ_INT(save_chunk_read(&s_un, &s_c, -3, 0), 1);
    s_c.blocks[50][2][2] = BLOCK_GLASS;
    CHECK_EQ_INT(save_chunk_write(&s_un, &s_c, -3, 0), 1);
    for (i = 0; i < 2; i++) {
        CHECK_EQ_INT(all_read(&s_sw, s_top, top, 0), top);
        CHECK_EQ_INT(save_chunk_read(&s_sw, &s_c, 0, 0) && s_c.blocks[110][1][1] == BLOCK_GLASS &&
                         s_c.blocks[110][1][2] != BLOCK_GLASS,
                     1);
        CHECK_EQ_INT(save_chunk_read(&s_sw, &s_c, 1, 0) && s_c.blocks[110][1][2] == BLOCK_GLASS, 1);
        CHECK_EQ_INT(s_sw.saved.count, top + 1);
        CHECK_EQ_INT(all_read(&s_un, s_under, under, 1), under);
        CHECK_EQ_INT(save_chunk_read(&s_un, &s_c, -3, 0) && s_c.blocks[50][2][2] == BLOCK_GLASS, 1);
        save_world_close(&s_un);
        save_world_close(&s_sw);
        CHECK_EQ_INT(save_world_open(&s_sw, ROOT, 1, false), 1);
        open_under();
    }
    save_world_close(&s_un);
    save_world_close(&s_sw);

    /* The backup v0.3.1 made (its chunks as v0.3.1 copied them) restores. */
    CHECK_EQ_INT(save_backup_restore(ROOT, 1), 1);
    CHECK_EQ_INT(save_world_open(&s_sw, ROOT, 1, false), 1);
    CHECK_EQ_INT(reads(&s_sw, &s_top[0]) && reads(&s_sw, &s_top[2]) && reads(&s_sw, &s_top[4]) &&
                     reads(&s_sw, &s_top[5]) && reads(&s_sw, &s_top[6]),
                 1);
    open_under();
    CHECK_EQ_INT(reads(&s_un, &s_under[1]), 1);
    save_world_close(&s_un);
    save_world_close(&s_sw);

    /* A backup made now of the v0.3.1 world keeps every chunk, the ones
     * with a door's state too (v0.3.1's copy dropped those), and restores. */
    wipe(ROOT);
    CHECK_EQ_INT(copy_tree(FIX, ROOT), 1);
    wipe(ROOT "/backups");
    CHECK_EQ_INT(save_backup_make(ROOT, 1), 1);
    CHECK_EQ_INT(save_backup_restore(ROOT, 1), 1);
    CHECK_EQ_INT(save_world_open(&s_sw, ROOT, 1, false), 1);
    CHECK_EQ_INT(all_read(&s_sw, s_top, top, -1), top);
    open_under();
    CHECK_EQ_INT(all_read(&s_un, s_under, under, -1), under);
    save_world_close(&s_un);
    save_world_close(&s_sw);
}
