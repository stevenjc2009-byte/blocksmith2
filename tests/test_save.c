#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "block.h"
#include "keymap.h"
#include "save.h"
#include "save_internal.h"
#include "sky.h"
#include "stream.h"
#include "terrain.h"
#include "test.h"

/* Row 2-04: saving and loading, the packing half (bytes in, bytes out) and
 * the autosave timer. The files are in test_save_files.c. */

static Chunk s_a, s_b;
static uint8_t s_buf[SAVE_RLE_MAX + 64];

static int chunks_equal(const Chunk *a, const Chunk *b)
{
    return memcmp(a->blocks, b->blocks, sizeof a->blocks) == 0;
}

/* --- packing --- */

static void test_crc(void)
{
    CHECK_EQ_INT(save_crc32("123456789", 9) == 0xCBF43926u, 1);
    CHECK_EQ_INT(save_crc32("", 0) == 0u, 1);
    CHECK_EQ_INT(save_crc32("a", 1) == 0xE8B7BE43u, 1);
}

static void rle_round_trip(const Chunk *c, size_t want_n)
{
    size_t n = save_rle_pack(c, s_buf);

    CHECK_EQ_INT(n % 2 == 0 && n >= 2 && n <= SAVE_RLE_MAX, 1);
    if (want_n)
        CHECK_EQ_INT((int)n, (int)want_n);
    memset(s_b.blocks, 0x77, sizeof s_b.blocks);
    CHECK_EQ_INT(save_rle_unpack(s_buf, n, &s_b), 1);
    CHECK_EQ_INT(chunks_equal(c, &s_b), 1);
}

static void test_rle(void)
{
    uint8_t *b = &s_a.blocks[0][0][0];
    size_t i, n;

    /* All air: runs of 255 and the rest. */
    memset(s_a.blocks, BLOCK_AIR, sizeof s_a.blocks);
    rle_round_trip(&s_a, 2 * ((SAVE_CHUNK_BLOCKS + 254) / 255));
    /* The seed's ground, a few chunks. */
    terrain_fill_chunk(&s_a, 2026, 0, 0);
    rle_round_trip(&s_a, 0);
    terrain_fill_chunk(&s_a, 7, -5, 13);
    rle_round_trip(&s_a, 0);
    /* Ground packs small: under a tenth of the worst case. */
    CHECK_EQ_INT(save_rle_pack(&s_a, s_buf) < SAVE_RLE_MAX / 10, 1);
    /* The worst case: every block unlike the one before. */
    for (i = 0; i < SAVE_CHUNK_BLOCKS; i++)
        b[i] = (uint8_t)(i % 2 ? BLOCK_STONE : BLOCK_GRASS);
    rle_round_trip(&s_a, SAVE_RLE_MAX);
    /* Runs longer than 255 split; every block kind. */
    for (i = 0; i < SAVE_CHUNK_BLOCKS; i++)
        b[i] = (uint8_t)((i / 300) % BLOCK_COUNT);
    rle_round_trip(&s_a, 0);
    /* One different block at each end. */
    memset(s_a.blocks, BLOCK_DIRT, sizeof s_a.blocks);
    b[0] = BLOCK_STONE;
    b[SAVE_CHUNK_BLOCKS - 1] = BLOCK_GRASS;
    rle_round_trip(&s_a, 0);

    /* Runs that do not fill the chunk exactly, or are not runs, fail. */
    memset(s_a.blocks, BLOCK_AIR, sizeof s_a.blocks);
    n = save_rle_pack(&s_a, s_buf);
    CHECK_EQ_INT(save_rle_unpack(s_buf, n, &s_b), 1);       /* (good to start) */
    CHECK_EQ_INT(save_rle_unpack(s_buf, n - 2, &s_b), 0);   /* a run short */
    CHECK_EQ_INT(save_rle_unpack(s_buf, n - 1, &s_b), 0);   /* odd */
    CHECK_EQ_INT(save_rle_unpack(s_buf, 0, &s_b), 0);       /* nothing */
    s_buf[n] = 1;
    s_buf[n + 1] = BLOCK_AIR;
    CHECK_EQ_INT(save_rle_unpack(s_buf, n + 2, &s_b), 0);   /* a run too many */
    s_buf[n] = 0;
    CHECK_EQ_INT(save_rle_unpack(s_buf, n + 2, &s_b), 0);   /* an empty run at the end */
    s_buf[0] = 0;
    CHECK_EQ_INT(save_rle_unpack(s_buf, n, &s_b), 0);       /* an empty run */
    s_buf[0] = 255;
    s_buf[1] = (uint8_t)BLOCK_COUNT; /* blk-: no such block while BLOCK_COUNT < 256 */
    CHECK_EQ_INT(save_rle_unpack(s_buf, n, &s_b), block_id_ok((uint8_t)BLOCK_COUNT));
    CHECK_EQ_INT(block_id_ok((uint8_t)BLOCK_COUNT), BLOCK_COUNT == 256);
    s_buf[1] = 255;
    CHECK_EQ_INT(save_rle_unpack(s_buf, n, &s_b), block_id_ok(255));
    s_buf[1] = BLOCK_AIR;
    CHECK_EQ_INT(save_rle_unpack(s_buf, n, &s_b), 1);       /* (put back) */
    /* The last run reaching past the end. */
    s_buf[n - 2] = (uint8_t)(s_buf[n - 2] + 1);
    CHECK_EQ_INT(save_rle_unpack(s_buf, n, &s_b), 0);
}

static void settings_fill(SaveSettings *s, int view, int last)
{
    s->view = view;
    s->last = last;
    s->music = 4;
    s->sound = SAVE_VOLUME_MAX;
    s->look = SAVE_LOOK_MAX;
    s->fps = false;
    s->invert = true;
    s->overlap = false; /* OPT-3 */
    {
        KeyMap m;

        keymap_default(&m);
        memcpy(s->keys, m.button, sizeof s->keys);
    }
    s->camera = 2; /* row 7-08: in front */
}

/* Pack in, spoil byte `at` to v (re-sealed, so only the range check can
 * say no) and unpack: 1 if it is read. */
static int settings_with(const SaveSettings *in, int at, int v)
{
    uint8_t buf[SAVE_SETTINGS_SIZE];
    SaveSettings out;

    save_settings_pack(in, buf);
    buf[at] = (uint8_t)v;
    seal_as(buf, SAVE_SETTINGS_SIZE, "BS2S", 7u); /* row 7-09's version */
    return save_settings_unpack(buf, SAVE_SETTINGS_SIZE, &out);
}

static void test_settings_pack(void)
{
    SaveSettings in, out;
    uint8_t buf[SAVE_SETTINGS_SIZE];
    int v, k;
    static const int lasts[4] = { 0, 1, 77, SAVE_WORLDS_MAX };
    static const uint8_t breaks[4] = { KEYMAP_DLEFT, KEYMAP_DRIGHT, KEYMAP_DLEFT, KEYMAP_R };

    for (v = STREAM_VIEW_MIN; v <= STREAM_VIEW_MAX; v++)
        for (k = 0; k < 4; k++) {
            settings_fill(&in, v, lasts[k]);
            in.music = k;
            in.fps = k & 1;
            in.invert = (k & 2) != 0;
            in.look = SAVE_LOOK_MIN + k;
            in.keys[KEYMAP_BREAK] = breaks[k]; /* free buttons, then its own */
            in.camera = k % SAVE_CAMERA_MODES;  /* row 7-08 */
            save_settings_pack(&in, buf);
            memset(&out, 0x55, sizeof out);
            CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE, &out), 1);
            CHECK_EQ_INT(out.view, v);
            CHECK_EQ_INT(out.last, lasts[k]);
            CHECK_EQ_INT(out.music == k && out.sound == SAVE_VOLUME_MAX, 1);
            CHECK_EQ_INT(out.look, SAVE_LOOK_MIN + k);
            CHECK_EQ_INT(out.fps == (k & 1) && out.invert == ((k & 2) != 0), 1);
            CHECK_EQ_INT(memcmp(out.keys, in.keys, sizeof in.keys), 0);
            CHECK_EQ_INT(out.camera, k % SAVE_CAMERA_MODES);
        }
    settings_fill(&in, STREAM_VIEW_MIN - 1, 1);
    save_settings_pack(&in, buf);
    CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE, &out), 0);
    in.view = STREAM_VIEW_MAX_NEW; /* a New 3DS's longest view is kept as it is */
    save_settings_pack(&in, buf);
    CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE, &out), 1);
    CHECK_EQ_INT(out.view, STREAM_VIEW_MAX_NEW);
    in.view = STREAM_VIEW_MAX_NEW + 1;
    save_settings_pack(&in, buf);
    CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE, &out), 0);
    in.view = STREAM_VIEW_MIN;
    in.last = SAVE_WORLDS_MAX + 1;
    save_settings_pack(&in, buf);
    CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE, &out), 0);
    /* Each new byte's range (13 music, 14 sounds, 15 look speed, 16 flags). */
    in.last = 3;
    CHECK_EQ_INT(settings_with(&in, 13, SAVE_VOLUME_MAX), 1);
    CHECK_EQ_INT(settings_with(&in, 13, SAVE_VOLUME_MAX + 1), 0);
    CHECK_EQ_INT(settings_with(&in, 14, 0), 1);
    CHECK_EQ_INT(settings_with(&in, 14, SAVE_VOLUME_MAX + 1), 0);
    CHECK_EQ_INT(settings_with(&in, 15, SAVE_LOOK_MIN), 1);
    CHECK_EQ_INT(settings_with(&in, 15, SAVE_LOOK_MIN - 1), 0);
    CHECK_EQ_INT(settings_with(&in, 15, SAVE_LOOK_MAX + 1), 0);
    CHECK_EQ_INT(settings_with(&in, 16, 3), 1);
    CHECK_EQ_INT(settings_with(&in, 16, 7), 1); /* OPT-3: 4 is OVERLAP */
    CHECK_EQ_INT(settings_with(&in, 16, 8), 0);
    /* Row 7-03: each button byte (17 ..) a button, no two the same. */
    CHECK_EQ_INT(settings_with(&in, 17 + KEYMAP_SNEAK, KEYMAP_DRIGHT), 1);
    CHECK_EQ_INT(settings_with(&in, 17 + KEYMAP_SNEAK, KEYMAP_BUTTONS), 0);
    CHECK_EQ_INT(settings_with(&in, 17 + KEYMAP_SNEAK, KEYMAP_R), 0); /* break's */
    CHECK_EQ_INT(settings_with(&in, 17, KEYMAP_BUTTONS), 0);
    /* A spoilt byte, mark, size or version. */
    save_settings_pack(&in, buf);
    buf[9] ^= 1;
    CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE, &out), 0);
    buf[9] ^= 1;
    buf[0] = 'X';
    CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE, &out), 0);
    buf[0] = 'B';
    CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE, &out), 1);
    CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE - 1, &out), 0);
    CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE_V1, &out), 0);
    seal_as(buf, SAVE_SETTINGS_SIZE, "BS2S", 1u);
    CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE, &out), 0);
    seal_as(buf, SAVE_SETTINGS_SIZE, "BS2S", 2u);
    CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE, &out), 0);
    seal_as(buf, SAVE_SETTINGS_SIZE, "BS2S", 3u); /* row 7-08: 3 is 28 bytes, not 56 */
    CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE, &out), 0);
    seal_as(buf, SAVE_SETTINGS_SIZE, "BS2S", 4u); /* row 7-13: 4 is 30 bytes, not 56 */
    CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE, &out), 0);
    seal_as(buf, SAVE_SETTINGS_SIZE, "BS2S", 5u); /* row 7-12: 5 is 33 bytes, not 56 */
    CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE, &out), 0);
    seal_as(buf, SAVE_SETTINGS_SIZE, "BS2S", 8u); /* row 7-09: no version 8 yet */
    CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE, &out), 0);
    seal_as(buf, SAVE_SETTINGS_SIZE, "BS2S", 7u);
    CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE_V2, &out), 0);

    /* A settings.dat from row 7-02 (version 2, 21 bytes): read whole, with
     * the buttons as out of the box. */
    {
        KeyMap m;

        keymap_default(&m);
        settings_fill(&in, STREAM_VIEW_MAX, 5);
        in.music = 2;
        save_settings_pack(&in, buf);
        seal_as(buf, SAVE_SETTINGS_SIZE_V2, "BS2S", 2u);
        memset(&out, 0x55, sizeof out);
        CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE_V2, &out), 1);
        CHECK_EQ_INT(out.view == STREAM_VIEW_MAX && out.last == 5 && out.music == 2, 1);
        CHECK_EQ_INT(out.look == SAVE_LOOK_MAX && !out.fps && out.invert, 1);
        CHECK_EQ_INT(memcmp(out.keys, m.button, sizeof m.button), 0);
        buf[16] = 4; /* its own ranges still checked */
        seal_as(buf, SAVE_SETTINGS_SIZE_V2, "BS2S", 2u);
        CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE_V2, &out), 0);
        buf[16] = 0;
        seal_as(buf, SAVE_SETTINGS_SIZE_V2, "BS2S", 3u); /* a 21-byte version 3 */
        CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE_V2, &out), 0);
    }

    /* A settings.dat from before row 7-02 (version 1, 17 bytes: view and
     * last): read, with full volumes, the default look speed, fps shown. */
    memset(buf, 0xEE, sizeof buf);
    buf[8] = STREAM_VIEW_MAX;
    buf[9] = 7;
    buf[10] = buf[11] = buf[12] = 0;
    seal_as(buf, SAVE_SETTINGS_SIZE_V1, "BS2S", 1u);
    memset(&out, 0x55, sizeof out);
    CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE_V1, &out), 1);
    CHECK_EQ_INT(out.view == STREAM_VIEW_MAX && out.last == 7, 1);
    CHECK_EQ_INT(out.music == SAVE_VOLUME_MAX && out.sound == SAVE_VOLUME_MAX, 1);
    CHECK_EQ_INT(out.look, SAVE_LOOK_DEFAULT);
    CHECK_EQ_INT(out.fps == true && out.invert == false, 1);
    CHECK_EQ_INT(out.keys[KEYMAP_BREAK] == KEYMAP_R && out.keys[KEYMAP_SNEAK] == KEYMAP_DDOWN, 1);
    {
        /* Byte 16 of a version 1 file is seal: fps and invert never read
         * from it, whichever bits it happens to have. */
        int last, seen = 0;

        for (last = 0; last < 16; last++) {
            buf[9] = (uint8_t)last;
            seal_as(buf, SAVE_SETTINGS_SIZE_V1, "BS2S", 1u);
            seen |= 1 << (buf[16] & 3);
            CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE_V1, &out), 1);
            CHECK_EQ_INT(out.fps == true && out.invert == false, 1);
        }
        CHECK_EQ_INT(seen, 15); /* all four low-bit pairs came up */
        buf[9] = 7;
    }
    buf[8] = STREAM_VIEW_MAX_NEW + 1; /* its own ranges still checked */
    seal_as(buf, SAVE_SETTINGS_SIZE_V1, "BS2S", 1u);
    CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE_V1, &out), 0);
    buf[8] = STREAM_VIEW_MIN;
    seal_as(buf, SAVE_SETTINGS_SIZE_V1, "BS2S", 2u); /* a 17-byte version 2 */
    CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE_V1, &out), 0);
}

static void name_round_trip(int cx, int cz)
{
    char name[32];
    int x = 12345, z = 12345;

    save_chunk_name(name, cx, cz);
    CHECK_EQ_INT((int)strlen(name) < 32, 1);
    CHECK_EQ_INT(save_chunk_name_parse(name, &x, &z), 1);
    CHECK_EQ_INT(x, cx);
    CHECK_EQ_INT(z, cz);
    strcat(name, ".tmp");
    x = z = 12345;
    CHECK_EQ_INT(save_chunk_name_parse(name, &x, &z), 1);
    CHECK_EQ_INT(x == cx && z == cz, 1);
}

static void test_names(void)
{
    static const char *const bad[] = {
        "x+3z1.chk", "x03z1.chk", "x-0z1.chk", "x3z-0.chk", "x3z01.chk", "x3z1.chk.bak",
        "x3z1", "y3z1.chk", "x3z.chk", "xz1.chk", "x3z1.chkx", "x3z1.CHK", "X3z1.chk",
        "x2147483648z0.chk", "x-2147483649z0.chk", "x12345678901z0.chk", "x3 z1.chk",
        "world.dat", "world.dat.tmp", ".", "..", "", "x-z1.chk", "x3z1.tmp", "x3z1.chk.tmp.tmp"
    };
    char name[32];
    size_t i;
    int x, z, rejected = 0;

    save_chunk_name(name, -3, 12);
    CHECK_EQ_INT(strcmp(name, "x-3z12.chk"), 0);
    name_round_trip(0, 0);
    name_round_trip(-1, 1);
    name_round_trip(10, -10);
    name_round_trip(INT_MIN, INT_MAX);
    name_round_trip(INT_MAX, INT_MIN);
    for (i = 0; i < sizeof bad / sizeof bad[0]; i++)
        rejected += !save_chunk_name_parse(bad[i], &x, &z);
    CHECK_EQ_INT(rejected, (int)(sizeof bad / sizeof bad[0]));
}

static void test_set(void)
{
    SaveChunkSet s;
    int i, all = 1, none = 1;

    save_set_init(&s);
    CHECK_EQ_INT(save_set_has(&s, 0, 0), 0);
    CHECK_EQ_INT(s.count, 0);
    for (i = 0; i < 10000; i++)
        all &= save_set_add(&s, i % 100 - 50, (i / 100) * 7 - 300);
    CHECK_EQ_INT(all, 1);
    CHECK_EQ_INT(s.count, 10000);
    CHECK_EQ_INT(s.count * 2 <= s.cap, 1);
    for (i = 0; i < 10000; i++)
        all &= save_set_has(&s, i % 100 - 50, (i / 100) * 7 - 300);
    CHECK_EQ_INT(all, 1);
    /* Neighbours never added are not there. */
    for (i = 0; i < 10000; i++)
        none &= !save_set_has(&s, i % 100 - 50, (i / 100) * 7 - 299);
    CHECK_EQ_INT(none, 1);
    CHECK_EQ_INT(save_set_has(&s, 50, -300), 0);
    /* Adding again changes nothing. */
    CHECK_EQ_INT(save_set_add(&s, -50, -300), 1);
    CHECK_EQ_INT(s.count, 10000);
    /* The extremes. */
    CHECK_EQ_INT(save_set_add(&s, INT_MIN, INT_MAX), 1);
    CHECK_EQ_INT(save_set_add(&s, INT_MAX, INT_MIN), 1);
    CHECK_EQ_INT(save_set_has(&s, INT_MIN, INT_MAX) && save_set_has(&s, INT_MAX, INT_MIN), 1);
    CHECK_EQ_INT(save_set_has(&s, INT_MIN, INT_MIN), 0);
    CHECK_EQ_INT(s.count, 10002);
    save_set_free(&s);
    CHECK_EQ_INT(s.count == 0 && s.cap == 0 && !save_set_has(&s, -50, -300), 1);
}

/* A chunk file reads only as the chunk its head names: one place off in
 * either direction alone is refused. */
static void test_chunk_head(void)
{
    long n;

    terrain_fill_chunk(&s_a, 2026, 3, -2);
    n = (long)save_chunk_pack(&s_a, 3, -2, s_buf);
    memset(s_b.blocks, 0x55, sizeof s_b.blocks);
    CHECK_EQ_INT(save_chunk_unpack(s_buf, n, 3, -2, &s_b), 1);
    CHECK_EQ_INT(chunks_equal(&s_a, &s_b), 1);
    CHECK_EQ_INT(save_chunk_unpack(s_buf, n, 4, -2, &s_b), 0);
    CHECK_EQ_INT(save_chunk_unpack(s_buf, n, 3, -1, &s_b), 0);
    CHECK_EQ_INT(save_chunk_unpack(s_buf, n, -2, 3, &s_b), 0);
}

static void test_due(void)
{
    CHECK_EQ_INT(save_due(0, 0), 0);
    CHECK_EQ_INT(save_due(SAVE_AUTOSAVE_MS - 1, 0), 0);
    CHECK_EQ_INT(save_due(SAVE_AUTOSAVE_MS, 0), 1);
    CHECK_EQ_INT(save_due(SAVE_AUTOSAVE_MS + 1, 0), 1);
    CHECK_EQ_INT(save_due(5000 + SAVE_AUTOSAVE_MS - 1, 5000), 0);
    CHECK_EQ_INT(save_due(5000 + SAVE_AUTOSAVE_MS, 5000), 1);
    CHECK_EQ_INT(save_due(5, 10), 0); /* the clock went back */
    CHECK_EQ_INT(save_due(0, UINT64_MAX), 0);
    CHECK_EQ_INT(save_due(UINT64_MAX, UINT64_MAX - SAVE_AUTOSAVE_MS), 1);
    CHECK_EQ_INT(save_due(UINT64_MAX, UINT64_MAX - SAVE_AUTOSAVE_MS + 1), 0);
    CHECK_EQ_INT(SAVE_AUTOSAVE_MS == 180000u, 1);
}

void test_save(void)
{
    test_crc();
    test_rle();
    test_save_info();
    test_settings_pack();
    test_names();
    test_set();
    test_chunk_head();
    test_due();
}
