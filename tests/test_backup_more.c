#include <stdio.h>
#include <string.h>

#include "save.h"
#include "save_map.h"
#include "save_stats.h"
#include "test.h"
#include "test_backup_files.h"

/* A world's backup keeps its map.dat (row 7-04) and stats.dat (row 7-06)
 * too: made, put back, and a damaged one left out, as for every other
 * world file. map.dat is filled to the most a map holds, the biggest file
 * a world has. */

#define ROOT "build-host/backupmore"
#define W1 ROOT "/worlds/1/"
#define B1 ROOT "/backups/1/"

static SaveWorld s_sw;
static MapStore s_map;
static Stats s_st;
static uint8_t s_buf[SAVE_MAP_MAX], s_got[SAVE_MAP_MAX + 1];

/* Does path hold just buf's n bytes? */
static int holds(const char *path, const uint8_t *buf, size_t n)
{
    long got = file_read(path, s_got, sizeof s_got);

    return got == (long)n && memcmp(s_got, buf, n) == 0;
}

static void write_world(void)
{
    SaveInfo info;

    memset(&info, 0, sizeof info);
    gamerules_new(&info.rules);
    info.health = 20;
    info.food = 20;
    weather_init(&info.weather, 1);
    CHECK_EQ_INT(save_world_open(&s_sw, ROOT, 1, true), 1);
    CHECK_EQ_INT(save_world_write(&s_sw, &info), 1);
    save_world_close(&s_sw);
}

/* One kind of file (name, its bytes buf, n of them) through a backup and a
 * restore, then damaged: not copied. */
static void one(const char *name, uint8_t *buf, size_t n)
{
    char w[64], b[64];

    snprintf(w, sizeof w, W1 "%s", name);
    snprintf(b, sizeof b, B1 "%s", name);
    CHECK_EQ_INT(file_write(w, buf, n), 1);
    CHECK_EQ_INT(save_backup_make(ROOT, 1), 1);
    CHECK_EQ_INT(holds(b, buf, n), 1);
    remove(w);
    CHECK_EQ_INT(save_backup_restore(ROOT, 1), 1);
    CHECK_EQ_INT(holds(w, buf, n), 1);
    buf[n / 2] ^= 4;
    CHECK_EQ_INT(file_write(w, buf, n), 1);
    CHECK_EQ_INT(save_backup_make(ROOT, 1), 1);
    CHECK_EQ_INT(file_read(b, s_got, sizeof s_got), -1);
    buf[n / 2] ^= 4;
    remove(w);
}

void test_backup_more(void)
{
    size_t n;
    int i;

    wipe(ROOT);
    CHECK_EQ_INT(save_root_make(ROOT), 1);
    write_world();
    /* map.dat, every chunk it has room for in use. */
    mapstore_init(&s_map);
    for (i = 0; i < MAP_CHUNKS; i++) {
        s_map.chunk[i].cx = i % 40 - 20;
        s_map.chunk[i].cz = i / 40 - 13;
        memset(s_map.chunk[i].top, 1 + i % 3, MAP_COLUMNS);
        memset(s_map.chunk[i].height, 60 + i % 5, MAP_COLUMNS);
    }
    s_map.used = MAP_CHUNKS;
    for (i = 0; i < MAP_FAR_CHUNKS; i++) { /* and every coarse one */
        s_map.far[i].cx = i % 64 + 100;
        s_map.far[i].cz = i / 64;
        memset(s_map.far[i].top, 1, MAP_FAR_COLUMNS);
        memset(s_map.far[i].height, 70, MAP_FAR_COLUMNS);
    }
    s_map.far_used = MAP_FAR_CHUNKS;
    n = save_map_pack(&s_map, s_buf);
    CHECK_EQ_INT((long)n, (long)SAVE_MAP_MAX);
    one("map.dat", s_buf, n);
    /* stats.dat. */
    stats_init(&s_st);
    for (i = 0; i < STATS_COUNT; i++)
        s_st.n[i] = 1000u * (uint32_t)i + 7u;
    save_stats_pack(&s_st, s_buf);
    one("stats.dat", s_buf, SAVE_STATS_SIZE);
    wipe(ROOT);
}
