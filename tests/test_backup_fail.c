#include <stdio.h>
#include <string.h>

#include "save.h"
#include "save_io.h"
#include "test.h"
#include "test_backup_files.h"

/* bugs-3: a backup or a restore that fails anywhere (card full: every write
 * and rename from the n-th on fails; power cut: the same, and nothing after
 * it runs at all, the clean-up included) leaves a whole copy, the old or the
 * new one, never none and never a mix. */

#define CHECK(c) CHECK_EQ_INT((c) ? 1 : 0, 1)

#define ROOT "build-host/backupfail"
#define W1 ROOT "/worlds/1"
#define B1 ROOT "/backups/1"

static SaveWorld s_sw;
static Chunk s_c;
/* the world.dat and chunk file bytes of state 1 and 2, as written */
static uint8_t s_ref[2][2][SAVE_CHUNK_FILE_MAX];
static long s_len[2][2];
static uint8_t s_got[SAVE_CHUNK_FILE_MAX];

/* World 1 in state k (0 or 1): its own seed and chunk block, and a copy of
 * both files as reference. */
static void write_world(int k)
{
    SaveInfo info;

    memset(&info, 0, sizeof info);
    gamerules_new(&info.rules);
    info.seed = 100u + (uint32_t)k;
    info.health = 20;
    info.food = 20;
    weather_init(&info.weather, 1);
    memset(&s_c, 0, sizeof s_c);
    s_c.blocks[0][0][0] = k ? BLOCK_DIRT : BLOCK_STONE;
    CHECK_EQ_INT(save_world_open(&s_sw, ROOT, 1, true), 1);
    CHECK_EQ_INT(save_world_write(&s_sw, &info), 1);
    CHECK_EQ_INT(save_chunk_write(&s_sw, &s_c, 0, 0), 1);
    save_world_close(&s_sw);
    s_len[k][0] = file_read(W1 "/world.dat", s_ref[k][0], SAVE_CHUNK_FILE_MAX);
    s_len[k][1] = file_read(W1 "/x0z0.chk", s_ref[k][1], SAVE_CHUNK_FILE_MAX);
    CHECK(s_len[k][0] > 0 && s_len[k][1] > 0);
}

/* Is dir (a folder path) whole in state k: both files as reference k? */
static int is_state(const char *dir, int k)
{
    static const char *const file[2] = {"/world.dat", "/x0z0.chk"};
    char p[128];
    int i;

    for (i = 0; i < 2; i++) {
        snprintf(p, sizeof p, "%s%s", dir, file[i]);
        if (file_read(p, s_got, sizeof s_got) != s_len[k][i] ||
            memcmp(s_got, s_ref[k][i], (size_t)s_len[k][i]) != 0)
            return 0;
    }
    return 1;
}

/* 1 or 2 for state 0 or 1; 0 for none or a mix. */
static int which(const char *dir)
{
    return is_state(dir, 0) ? 1 : is_state(dir, 1) ? 2 : 0;
}

/* The fixture: world in state 0, a backup of it, then the world moves on to
 * state 1. */
static void fixture(void)
{
    wipe(ROOT);
    CHECK_EQ_INT(save_root_make(ROOT), 1);
    write_world(0);
    CHECK_EQ_INT(save_backup_make(ROOT, 1), 1);
    write_world(1);
}

/* After a failure at operation n (dead: a power cut): the card back, the
 * game started again. */
static void back_up_again(void)
{
    g_save_fail_after = -1;
    g_save_fail_dead = false;
    CHECK_EQ_INT(save_root_make(ROOT), 1);
}

#define MAX_OPS 400

static void test_make_fails(bool dead)
{
    int n, ended = -1, tried = 0;

    for (n = 0; n < MAX_OPS && ended < 0; n++) {
        bool ok;
        int got;

        fixture();
        save_fail_reset();
        g_save_fail_after = n;
        g_save_fail_dead = dead;
        ok = save_backup_make(ROOT, 1);
        back_up_again();
        got = which(B1);
        tried++;
        /* never none, never a mix */
        CHECK(got == 1 || got == 2);
        /* assert which way: success is the new copy; a failure kept the
         * old one (a power cut after the swap may have the new) */
        if (ok)
            CHECK_EQ_INT(got, 2);
        else if (!dead)
            CHECK_EQ_INT(got, 1);
        /* no staging folder left behind, and the world itself untouched */
        CHECK_EQ_INT(is_dir(B1 ".new"), 0);
        CHECK_EQ_INT(is_dir(B1 ".old"), 0);
        CHECK_EQ_INT(is_state(W1, 1), 1);
        if (ok)
            ended = n;
    }
    CHECK(ended >= 4); /* a backup is more than a few writes */
    CHECK(tried == ended + 1);
}

static void test_restore_fails(bool dead)
{
    int n, ended = -1;

    for (n = 0; n < MAX_OPS && ended < 0; n++) {
        bool ok;
        int got;

        fixture();
        save_fail_reset();
        g_save_fail_after = n;
        g_save_fail_dead = dead;
        ok = save_backup_restore(ROOT, 1);
        back_up_again();
        got = which(W1);
        CHECK(got == 1 || got == 2);
        if (ok)
            CHECK_EQ_INT(got, 1); /* the backup holds state 0 */
        else if (!dead)
            CHECK_EQ_INT(got, 2); /* the world as it was */
        CHECK_EQ_INT(is_dir(W1 ".new"), 0);
        CHECK_EQ_INT(is_dir(W1 ".old"), 0);
        CHECK_EQ_INT(is_state(B1, 0), 1); /* the backup is kept */
        CHECK_EQ_INT(save_world_exists(ROOT, 1), 1);
        if (ok)
            ended = n;
    }
    CHECK(ended >= 4);
}

void test_backup_fail(void)
{
    test_make_fails(false);
    test_make_fails(true);
    test_restore_fails(false);
    test_restore_fails(true);
    g_save_fail_after = -1;
}
