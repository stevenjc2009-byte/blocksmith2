#include <stdio.h>
#include <string.h>

#include "block.h"
#include "save.h"
#include "save_internal.h"
#include "save_io.h"
#include "save_region.h"
#include "test.h"
#include "test_backup_files.h"
#include "test_save_region.h"
#include "test_v040.h"

/* OPT-14: region files (save_region.h): the region a chunk is in, the
 * names, the head's index, and a write cut short (card full, power cut)
 * never losing a chunk saved before. Files under build-host, wiped first. */

#define ROOT "build-host/saveregion"
#define W1 ROOT "/worlds/1"

static SaveWorld s_sw;
static Chunk s_c, s_e;
static uint8_t s_f[SAVE_REGION_HEAD + SAVE_REGION_SLOTS * SAVE_CHUNK_FILE_MAX];

void sr_fill(Chunk *c, int cx, int cz, int v)
{
    static const uint8_t kind[4] = {BLOCK_STONE, BLOCK_DIRT, BLOCK_GRASS, BLOCK_GLASS};
    int y;

    memset(c, 0, sizeof *c);
    for (y = 0; y < cx + 40; y++)
        c->blocks[y][1][1] = BLOCK_DIRT;
    for (y = 0; y < cz + 40; y++)
        c->blocks[y][2][2] = BLOCK_STONE;
    c->blocks[100][3][3] = kind[v & 3];
    c->blocks[101][3][3] = kind[(v >> 2) & 3];
}

int sr_reads(SaveWorld *sw, int cx, int cz, int v)
{
    memset(s_c.blocks, 0x55, sizeof s_c.blocks);
    if (!save_chunk_read(sw, &s_c, cx, cz))
        return 0;
    sr_fill(&s_e, cx, cz, v);
    return memcmp(s_c.blocks, s_e.blocks, sizeof s_c.blocks) == 0;
}

int sr_write(SaveWorld *sw, int cx, int cz, int v)
{
    sr_fill(&s_e, cx, cz, v);
    return save_chunk_write(sw, &s_e, cx, cz);
}

static void test_math(void)
{
    static const int c[] = {0, 3, 4, 7, 8, -1, -4, -5, -8, -9};
    static const int r[] = {0, 0, 1, 1, 2, -1, -1, -2, -2, -3};
    char name[32];
    int i, rx, rz;
    bool tmp;

    for (i = 0; i < (int)(sizeof c / sizeof c[0]); i++)
        CHECK_EQ_INT(save_region_of(c[i]), r[i]);
    CHECK_EQ_INT(save_region_slot(0, 0), 0);
    CHECK_EQ_INT(save_region_slot(3, 0), 3);
    CHECK_EQ_INT(save_region_slot(0, 1), 4);
    CHECK_EQ_INT(save_region_slot(-1, -1), 15);
    CHECK_EQ_INT(save_region_slot(-4, -4), 0);
    CHECK_EQ_INT(save_region_slot(5, 6), 9);
    CHECK_EQ_INT(save_region_slot(-3, 9), 5);
    save_region_name(name, -1, 0);
    CHECK_EQ_INT(strcmp(name, "r-1z0.reg"), 0);
    CHECK_EQ_INT(save_region_name_parse("r-1z0.reg", &rx, &rz, &tmp) && rx == -1 && rz == 0 && !tmp, 1);
    CHECK_EQ_INT(save_region_name_parse("r2z-3.reg.tmp", &rx, &rz, &tmp) && rx == 2 && rz == -3 && tmp, 1);
    CHECK_EQ_INT(save_region_name_parse("r1z1.chk", &rx, &rz, &tmp), 0);
    CHECK_EQ_INT(save_region_name_parse("r+1z1.reg", &rx, &rz, &tmp), 0);
    CHECK_EQ_INT(save_region_name_parse("r01z1.reg", &rx, &rz, &tmp), 0);
    CHECK_EQ_INT(save_region_name_parse("r1z1.reg.tmp.tmp", &rx, &rz, &tmp), 0);
    CHECK_EQ_INT(save_region_name_parse("x1z1.reg", &rx, &rz, &tmp), 0);
    CHECK_EQ_INT(save_region_name_parse("r1z1.regx", &rx, &rz, &tmp), 0);
    CHECK_EQ_INT(save_region_name_parse("r1z.reg", &rx, &rz, &tmp), 0);
}

static void open_w1(void)
{
    save_world_close(&s_sw);
    CHECK_EQ_INT(save_world_open(&s_sw, ROOT, 1, true), 1);
}

/* Every chunk of region (-1, -1), and a few round it, each read back as
 * written; the head lists them in slot order, one after another. */
static void test_index(void)
{
    static const int more[][2] = {{0, 0}, {3, 3}, {4, 0}, {-5, 7}, {-9, -1}};
    int cx, cz, k, s, ok = 0;
    long n;
    uint32_t at = SAVE_REGION_HEAD;

    wipe(ROOT);
    CHECK_EQ_INT(save_root_make(ROOT), 1);
    open_w1();
    for (cz = -4; cz <= -1; cz++)
        for (cx = -4; cx <= -1; cx++)
            CHECK_EQ_INT(sr_write(&s_sw, cx, cz, 0), 1);
    for (k = 0; k < 5; k++)
        CHECK_EQ_INT(sr_write(&s_sw, more[k][0], more[k][1], 1), 1);
    CHECK_EQ_INT(names_in(W1), 5); /* r-1z-1, r0z0, r1z0, r-2z1, r-3z-1 */
    open_w1();
    CHECK_EQ_INT(s_sw.saved.count, 21);
    for (cz = -4; cz <= -1; cz++)
        for (cx = -4; cx <= -1; cx++)
            ok += sr_reads(&s_sw, cx, cz, 0);
    for (k = 0; k < 5; k++)
        ok += sr_reads(&s_sw, more[k][0], more[k][1], 1);
    CHECK_EQ_INT(ok, 21);
    CHECK_EQ_INT(sr_reads(&s_sw, -4, 0, 0) || sr_reads(&s_sw, 1, 0, 1), 0); /* none there */
    n = file_read(W1 "/r-1z-1.reg", s_f, sizeof s_f);
    for (s = 0; s < SAVE_REGION_SLOTS; s++) {
        uint32_t off = get32(s_f + 16 + 8 * s), len = get32(s_f + 20 + 8 * s);

        CHECK_EQ_INT(off == at && len > SAVE_CHUNK_HEAD, 1);
        CHECK_EQ_INT((int32_t)get32(s_f + off + 8), -4 + s % 4);
        CHECK_EQ_INT((int32_t)get32(s_f + off + 12), -4 + s / 4);
        at += len;
    }
    CHECK_EQ_INT((long)at, n);
    /* One chunk written again: it changes, its neighbours do not. */
    CHECK_EQ_INT(sr_write(&s_sw, -2, -3, 2), 1);
    open_w1();
    CHECK_EQ_INT(sr_reads(&s_sw, -2, -3, 2) && sr_reads(&s_sw, -3, -3, 0) &&
                 sr_reads(&s_sw, -1, -3, 0) && sr_reads(&s_sw, -2, -4, 0), 1);
    /* A head whose index is not the file as written is not read: two
     * chunks swapped (resealed), or one running past the end. */
    n = file_read(W1 "/r-1z-1.reg", s_f, sizeof s_f);
    {
        uint8_t keep[16];

        memcpy(keep, s_f + 16, 8);
        memcpy(s_f + 16, s_f + 24, 8);
        memcpy(s_f + 24, keep, 8);
        put32(s_f + SAVE_REGION_HEAD - 4, save_crc32(s_f, SAVE_REGION_HEAD - 4));
        CHECK_EQ_INT(file_write(W1 "/r-1z-1.reg", s_f, (size_t)n), 1);
        open_w1();
        CHECK_EQ_INT(save_set_has(&s_sw.saved, -4, -4) || sr_reads(&s_sw, -3, -4, 0), 0);
        memcpy(s_f + 24, s_f + 16, 8);
        memcpy(s_f + 16, keep, 8);
        put32(s_f + 20 + 8 * 15, get32(s_f + 20 + 8 * 15) + 1);
        put32(s_f + SAVE_REGION_HEAD - 4, save_crc32(s_f, SAVE_REGION_HEAD - 4));
        CHECK_EQ_INT(file_write(W1 "/r-1z-1.reg", s_f, (size_t)n), 1);
        open_w1();
        CHECK_EQ_INT(sr_reads(&s_sw, -4, -4, 0), 0);
        put32(s_f + 20 + 8 * 15, get32(s_f + 20 + 8 * 15) - 1);
        put32(s_f + SAVE_REGION_HEAD - 4, save_crc32(s_f, SAVE_REGION_HEAD - 4));
        CHECK_EQ_INT(file_write(W1 "/r-1z-1.reg", s_f, (size_t)n), 1);
        open_w1();
        CHECK_EQ_INT(sr_reads(&s_sw, -4, -4, 0) && sr_reads(&s_sw, -2, -3, 2), 1); /* (put back) */
    }
    save_world_close(&s_sw);
}

/* World 1: (0, 0) and (1, 0) in r0z0.reg, (5, 5) in r1z1.reg, version 0. */
static void fixture(void)
{
    wipe(ROOT);
    CHECK_EQ_INT(save_root_make(ROOT), 1);
    open_w1();
    CHECK_EQ_INT(sr_write(&s_sw, 0, 0, 0) && sr_write(&s_sw, 1, 0, 0) && sr_write(&s_sw, 5, 5, 0), 1);
    open_w1();
}

/* Writes of (0, 0) and the new (2, 0) failing from the n-th card operation
 * on (dead: a power cut, nothing after it runs, no clean-up; else a card
 * full, or once: only that one fails): after, opened again, every chunk
 * saved before reads, as it was or as written, never lost. Returns whether
 * both writes went through. */
static int cut_at(int n, bool dead, bool once)
{
    int a, d, got;

    fixture();
    save_fail_reset();
    g_save_fail_after = n;
    g_save_fail_dead = dead;
    g_save_fail_once = once;
    a = sr_write(&s_sw, 0, 0, 1);
    d = sr_write(&s_sw, 2, 0, 1);
    g_save_fail_after = -1;
    g_save_fail_dead = g_save_fail_once = false;
    open_w1();
    got = sr_reads(&s_sw, 0, 0, a ? 1 : 0) || (!a && sr_reads(&s_sw, 0, 0, 1));
    CHECK_EQ_INT(got, 1);
    CHECK_EQ_INT(sr_reads(&s_sw, 1, 0, 0) && sr_reads(&s_sw, 5, 5, 0), 1);
    CHECK_EQ_INT(sr_reads(&s_sw, 2, 0, 1) == d || (!d && sr_reads(&s_sw, 2, 0, 1)), 1);
    /* and the game saves on from there, every chunk whole */
    CHECK_EQ_INT(sr_write(&s_sw, 0, 0, 3), 1);
    open_w1();
    CHECK_EQ_INT(sr_reads(&s_sw, 0, 0, 3) && sr_reads(&s_sw, 1, 0, 0) && sr_reads(&s_sw, 5, 5, 0), 1);
    CHECK_EQ_INT(names_in(W1), 2); /* no .tmp left once saved again */
    return a && d;
}

static void test_cut(void)
{
    int mode, n, ended;

    for (mode = 0; mode < 3; mode++) {
        ended = -1;
        for (n = 0; n < 40 && ended < 0; n++)
            if (cut_at(n, mode == 1, mode == 2) && mode != 2)
                ended = n;
        if (mode != 2)
            CHECK_EQ_INT(ended >= 5, 1); /* each write is more than a few operations */
    }
    /* The states a cut leaves, one by one. Only the .tmp (cut between the
     * old file's going and the rename): read, found again, put in place. */
    fixture();
    CHECK_EQ_INT(rename(W1 "/r0z0.reg", W1 "/r0z0.reg.tmp"), 0);
    CHECK_EQ_INT(sr_reads(&s_sw, 0, 0, 0), 1);
    open_w1();
    CHECK_EQ_INT(s_sw.saved.count == 3 && sr_reads(&s_sw, 1, 0, 0), 1);
    CHECK_EQ_INT(sr_write(&s_sw, 0, 0, 2), 1);
    CHECK_EQ_INT(file_read(W1 "/r0z0.reg.tmp", s_f, 4) < 0 && sr_reads(&s_sw, 1, 0, 0), 1);
    /* A .tmp cut short beside the file (cut while writing it): the file. */
    CHECK_EQ_INT(file_write(W1 "/r0z0.reg.tmp", (const uint8_t *)"\0\0\0\0junk", 8), 1);
    open_w1();
    CHECK_EQ_INT(sr_reads(&s_sw, 0, 0, 2) && sr_reads(&s_sw, 1, 0, 0), 1);
    CHECK_EQ_INT(sr_write(&s_sw, 1, 0, 2), 1);
    CHECK_EQ_INT(names_in(W1), 2);
    /* Only a .tmp cut short, no file: nothing from it, the rest still reads. */
    CHECK_EQ_INT(rename(W1 "/r1z1.reg", W1 "/r1z1.keep"), 0);
    CHECK_EQ_INT(file_write(W1 "/r1z1.reg.tmp", (const uint8_t *)"\0\0\0\0junk", 8), 1);
    open_w1();
    CHECK_EQ_INT(s_sw.saved.count, 2);
    CHECK_EQ_INT(sr_write(&s_sw, 6, 6, 1), 1); /* the junk put in place, then written over */
    CHECK_EQ_INT(sr_reads(&s_sw, 6, 6, 1) && file_read(W1 "/r1z1.reg.tmp", s_f, 4) < 0, 1);
    save_world_close(&s_sw);
    remove(W1 "/r1z1.keep");
}

void test_save_region(void)
{
    test_math();
    test_index();
    test_cut();
    test_save_region2();
}
