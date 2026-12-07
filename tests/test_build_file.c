#include <stdio.h>
#include <string.h>

#include "block.h"
#include "build.h"
#include "build_file.h"
#include "save.h"
#include "save_internal.h"
#include "save_io.h"
#include "test.h"

/* BUILD-2: the clipboard saved to the card in one of BUILD_SLOTS slots and
 * loaded back (in another world: a fresh Build), the slot turned with SLOT;
 * a damaged, wrong-version, wrongly sized or unknown-block file refused
 * with the clipboard left as it was; nothing written in survival. */

#define ROOT "build-host/buildfile-test"

static World s_w;
static Build s_b;
static int s_edit[BUILD_BATCH][3];
static uint8_t s_file[BUILD_FILE_MAX];

static void fresh(void)
{
    char path[SAVE_PATH_MAX];
    int k;

    test_world_cleared(&s_w);
    build_init(&s_b);
    s_b.root = ROOT;
    for (k = 0; k < BUILD_SLOTS; k++)
        if (build_file_path(path, ROOT, k)) {
            remove(path);
            strcat(path, ".tmp");
            remove(path);
        }
}

static void act(BuildReq req, const int at[3])
{
    BuildAim aim = { at != NULL, at ? at[0] : 0, at ? at[1] : 0, at ? at[2] : 0, 0 };

    s_b.req = req;
    build_act(&s_b, &s_w, GAMEMODE_CREATIVE, aim, BLOCK_STONE);
}

static void run(void)
{
    while (build_busy(&s_b))
        build_step(&s_b, &s_w, s_edit);
}

static void note_is(const char *want)
{
    char t[32];

    build_note_text(&s_b, t);
    CHECK_EQ_INT(strcmp(t, want), 0);
}

/* Copy the 3 x 2 x 2 box at (0, 10, 0): stone, dirt, glass, planks. */
static void copy_sample(void)
{
    const int a[3] = { 0, 10, 0 }, b[3] = { 2, 11, 1 };

    world_set(&s_w, 0, 10, 0, BLOCK_STONE);
    world_set(&s_w, 2, 10, 0, BLOCK_DIRT);
    world_set(&s_w, 0, 11, 1, BLOCK_GLASS);
    world_set(&s_w, 1, 10, 1, BLOCK_PLANKS);
    act(BREQ_MARK_A, a);
    act(BREQ_MARK_B, b);
    act(BREQ_COPY, NULL);
}

static bool slot_file(int slot)
{
    char path[SAVE_PATH_MAX];
    FILE *f;

    if (!build_file_path(path, ROOT, slot) || (f = fopen(path, "rb")) == NULL)
        return false;
    fclose(f);
    return true;
}

static void bf_round_trip(void)
{
    const int at[3] = { 20, 9, 20 };
    uint8_t clip[12];

    fresh();
    act(BREQ_SAVE, NULL);
    CHECK_EQ_INT(s_b.note, BNOTE_EMPTY_CLIP); /* nothing copied: nothing saved */
    CHECK_EQ_INT(slot_file(0), 0);
    copy_sample();
    memcpy(clip, s_b.clip, sizeof clip);
    act(BREQ_SAVE, NULL);
    CHECK_EQ_INT(s_b.note, BNOTE_SAVED);
    note_is("SAVED TO SLOT 1");
    CHECK_EQ_INT(slot_file(0), 1);
    /* Another world: a fresh Build, a cleared world. */
    test_world_cleared(&s_w);
    build_init(&s_b);
    s_b.root = ROOT;
    act(BREQ_LOAD, NULL);
    CHECK_EQ_INT(s_b.note, BNOTE_LOADED);
    note_is("LOADED SLOT 1");
    CHECK_EQ_INT(s_b.has_clip, 1);
    CHECK_EQ_INT(s_b.clip_dim[0] * 100 + s_b.clip_dim[1] * 10 + s_b.clip_dim[2], 322);
    CHECK_EQ_INT(memcmp(s_b.clip, clip, sizeof clip), 0);
    act(BREQ_PASTE, at);
    run();
    CHECK_EQ_INT(world_get(&s_w, 20, 10, 20), BLOCK_STONE);
    CHECK_EQ_INT(world_get(&s_w, 22, 10, 20), BLOCK_DIRT);
    CHECK_EQ_INT(world_get(&s_w, 20, 11, 21), BLOCK_GLASS);
    CHECK_EQ_INT(world_get(&s_w, 21, 10, 21), BLOCK_PLANKS);
}

static void bf_slots(void)
{
    fresh();
    {
        char path[SAVE_PATH_MAX];

        CHECK_EQ_INT(build_file_path(path, ROOT, 0), 1);
        CHECK_EQ_INT(strcmp(path, ROOT "/builds/build1.dat"), 0);
        CHECK_EQ_INT(build_file_path(path, ROOT, BUILD_SLOTS), 0);
        CHECK_EQ_INT(build_file_path(path, ROOT, -1), 0);
    }
    copy_sample();
    act(BREQ_SLOT, NULL);
    CHECK_EQ_INT(s_b.slot, 1);
    note_is("SLOT 2");
    act(BREQ_SAVE, NULL);
    note_is("SAVED TO SLOT 2");
    CHECK_EQ_INT(slot_file(0) * 10 + slot_file(1), 1);
    act(BREQ_SLOT, NULL);
    act(BREQ_SLOT, NULL);
    act(BREQ_SLOT, NULL);
    CHECK_EQ_INT(s_b.slot, 0); /* round to 1 again */
    act(BREQ_SLOT, NULL);
    act(BREQ_SLOT, NULL);
    s_b.has_clip = false;
    act(BREQ_LOAD, NULL); /* slot 3: never saved */
    CHECK_EQ_INT(s_b.note, BNOTE_NO_BUILD);
    note_is("NO BUILD IN SLOT 3");
    CHECK_EQ_INT(s_b.has_clip, 0);
}

static void reseal(uint8_t *p, size_t n)
{
    seal_as(p, n, "BS2B", BUILD_FILE_VERSION);
}

static void bf_refused(void)
{
    static Build other;
    size_t n;
    int k;

    fresh();
    copy_sample();
    n = build_file_pack(&s_b, s_file);
    CHECK_EQ_INT((int)n, BUILD_FILE_HEAD + 12 + 4);
    build_init(&other);
    CHECK_EQ_INT(build_file_unpack(&other, s_file, (long)n), 1);
    CHECK_EQ_INT(memcmp(other.clip, s_b.clip, 12), 0);
    build_init(&other);
    s_file[BUILD_FILE_HEAD + 3] ^= 1; /* a damaged byte */
    CHECK_EQ_INT(build_file_unpack(&other, s_file, (long)n), 0);
    s_file[BUILD_FILE_HEAD + 3] ^= 1;
    CHECK_EQ_INT(build_file_unpack(&other, s_file, (long)n - 1), 0); /* cut short */
    put32(s_file + 4, BUILD_FILE_VERSION + 1); /* a later version */
    put32(s_file + n - 4, save_crc32(s_file, n - 4));
    CHECK_EQ_INT(build_file_unpack(&other, s_file, (long)n), 0);
    reseal(s_file, n);
    CHECK_EQ_INT(build_file_unpack(&other, s_file, (long)n), 1);
    build_init(&other);
    for (k = 0; k < 3; k++) { /* each size 0, then one that does not match the length */
        uint32_t was = get32(s_file + 8 + 4 * k);

        put32(s_file + 8 + 4 * k, 0);
        reseal(s_file, n);
        CHECK_EQ_INT(build_file_unpack(&other, s_file, (long)n), 0);
        put32(s_file + 8 + 4 * k, was + 1);
        reseal(s_file, n);
        CHECK_EQ_INT(build_file_unpack(&other, s_file, (long)n), 0);
        put32(s_file + 8 + 4 * k, was);
    }
    put32(s_file + 8, 0x10001); /* sizes whose product wraps to the length */
    put32(s_file + 12, 0x10000);
    put32(s_file + 16, 0x10000);
    reseal(s_file, n);
    CHECK_EQ_INT(build_file_unpack(&other, s_file, (long)n), 0);
    n = build_file_pack(&s_b, s_file);
    s_file[BUILD_FILE_HEAD] = 255; /* WORLD-3: no unknown byte is left, 255 is the snow layer */
    reseal(s_file, n);
    CHECK_EQ_INT(BLOCK_COUNT, 256);
    CHECK_EQ_INT(build_file_unpack(&other, s_file, (long)n), 1);
    build_init(&other);
    n = build_file_pack(&s_b, s_file); /* a byte more than its sizes say */
    s_file[n] = 0;
    reseal(s_file, n + 1);
    CHECK_EQ_INT(build_file_unpack(&other, s_file, (long)n + 1), 0);
    CHECK_EQ_INT(other.has_clip, 0);
    CHECK_EQ_INT(other.clip[0], 0); /* nothing of a refused file taken */
    { /* sizes each in range whose product is over the cap, the length to match */
        static uint8_t big[BUILD_FILE_HEAD + 2 * BUILD_MAX_BLOCKS + 4];

        memset(big, 0, sizeof big);
        put32(big + 8, 2);
        put32(big + 12, 1);
        put32(big + 16, BUILD_MAX_BLOCKS);
        reseal(big, sizeof big);
        CHECK_EQ_INT(build_file_unpack(&other, big, (long)sizeof big), 0);
        CHECK_EQ_INT(other.has_clip, 0);
    }
    /* The same file on the card: refused, the clipboard kept. */
    {
        char path[SAVE_PATH_MAX], dir[SAVE_PATH_MAX];

        CHECK_EQ_INT(save_join(dir, ROOT, "builds") && save_make_dirs(dir), 1);
        CHECK_EQ_INT(build_file_path(path, ROOT, 0) && save_write_file(path, s_file, n), 1);
    }
    s_b.clip[0] = BLOCK_DIRT;
    act(BREQ_LOAD, NULL);
    CHECK_EQ_INT(s_b.note, BNOTE_NO_BUILD);
    CHECK_EQ_INT(s_b.clip[0], BLOCK_DIRT);
}

static void bf_busy_fail_survival(void)
{
    const int at[3] = { 20, 9, 20 };
    BuildReq r;

    fresh();
    copy_sample();
    act(BREQ_SAVE, NULL);
    act(BREQ_PASTE, at); /* working */
    s_b.clip[0] = BLOCK_DIRT;
    act(BREQ_LOAD, NULL);
    CHECK_EQ_INT(s_b.note, BNOTE_BUSY); /* not under a paste */
    CHECK_EQ_INT(s_b.clip[0], BLOCK_DIRT);
    run();
    act(BREQ_SLOT, NULL);
    save_fail_reset();
    g_save_fail_after = 0;
    g_save_fail_dead = true;
    act(BREQ_SAVE, NULL);
    g_save_fail_after = -1;
    g_save_fail_dead = false;
    CHECK_EQ_INT(s_b.note, BNOTE_SAVE_FAILED);
    note_is("COULD NOT SAVE");
    fresh();
    copy_sample();
    s_b.note = BNOTE_NONE;
    for (r = BREQ_SAVE; r <= BREQ_SLOT; r++) {
        s_b.req = r;
        build_act(&s_b, &s_w, GAMEMODE_SURVIVAL, (BuildAim){ true, 1, 9, 1, 0 }, BLOCK_STONE);
    }
    CHECK_EQ_INT(s_b.note, BNOTE_NONE); /* only in creative */
    CHECK_EQ_INT(s_b.slot, 0);
    CHECK_EQ_INT(slot_file(0), 0);
}

void test_build_file(void)
{
    bf_round_trip();
    bf_slots();
    bf_refused();
    bf_busy_fail_survival();
    fresh();
}
