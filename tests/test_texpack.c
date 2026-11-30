#include <stdio.h>
#include <string.h>

#include "blocktex.h"
#include "png.h"
#include "save_io.h"
#include "test.h"
#include "test_backup_files.h"
#include "texpack.h"

/* Row 7-12: texture packs (texpack.h): pack names, finding the packs,
 * laying a pack's tiles over the game's (a wholly see-through tile keeps
 * the game's own), every pack that cannot be used leaving the game's own
 * picture whole and saying why, and MAKE TEMPLATE's file reading back as
 * the game's own picture. The file tests work in a folder of their own
 * under build-host (wiped first), never on a real SD card. */

#define ROOT "build-host/texpack"
#define TEXELS (BLOCKTEX_SIZE * BLOCKTEX_SIZE)
#define TILES (BLOCKTEX_PER_ROW * BLOCKTEX_PER_ROW)

static uint32_t s_ref[TEXELS], s_atlas[TEXELS], s_pic[TEXELS];
static uint8_t s_png[270000];
static uint8_t s_big[TEXPACK_FILE_MAX + 1];

/* Texel (x, y) of tile t. */
static uint32_t *texel(uint32_t *pic, int t, int x, int y)
{
    return pic + ((t / BLOCKTEX_PER_ROW) * BLOCKTEX_TILE + y) * BLOCKTEX_SIZE +
           (t % BLOCKTEX_PER_ROW) * BLOCKTEX_TILE + x;
}

/* Is tile t of a the same as tile t of b? */
static int same_tile(uint32_t *a, uint32_t *b, int t)
{
    int y;

    for (y = 0; y < BLOCKTEX_TILE; y++)
        if (memcmp(texel(a, t, 0, y), texel(b, t, 0, y), BLOCKTEX_TILE * 4) != 0)
            return 0;
    return 1;
}

static void fill_tile(uint32_t *pic, int t, uint32_t v)
{
    int x, y;

    for (y = 0; y < BLOCKTEX_TILE; y++)
        for (x = 0; x < BLOCKTEX_TILE; x++)
            *texel(pic, t, x, y) = v;
}

/* ROOT/packs/<name> made, and pic (w x h) as its atlas.png if pic. */
static void put_pack(const char *name, const uint32_t *pic, int w, int h)
{
    char dir[SAVE_PATH_MAX], path[SAVE_PATH_MAX];
    size_t n;

    snprintf(dir, sizeof dir, ROOT "/packs/%s", name);
    CHECK_EQ_INT(save_make_dirs(dir), 1);
    if (pic == NULL)
        return;
    CHECK_EQ_INT(save_join(path, dir, TEXPACK_FILE), 1);
    n = png_encode_rgba(pic, w, h, s_png, sizeof s_png);
    CHECK_EQ_INT(n > 0, 1);
    CHECK_EQ_INT(file_write(path, s_png, n), 1);
}

static void put_file(const char *name, const uint8_t *data, size_t n)
{
    char path[SAVE_PATH_MAX];

    snprintf(path, sizeof path, ROOT "/packs/%s/atlas.png", name);
    CHECK_EQ_INT(file_write(path, data, n), 1);
}

static void test_names(void)
{
    CHECK_EQ_INT(texpack_name_valid("a"), 1);
    CHECK_EQ_INT(texpack_name_valid("Stone-Age_09"), 1);
    CHECK_EQ_INT(texpack_name_valid("ABCDEFGHIJKLMNOP"), 1); /* 16 */
    CHECK_EQ_INT(texpack_name_valid("ABCDEFGHIJKLMNOPQ"), 0); /* 17 */
    CHECK_EQ_INT(texpack_name_valid(""), 0);
    CHECK_EQ_INT(texpack_name_valid("a b"), 0);
    CHECK_EQ_INT(texpack_name_valid("a.b"), 0);
    CHECK_EQ_INT(texpack_name_valid(".."), 0);
    CHECK_EQ_INT(texpack_name_valid("a/b"), 0);
    CHECK_EQ_INT(texpack_name_valid("\xC3\xA9"), 0);
}

static void test_list(void)
{
    char names[TEXPACK_MAX][TEXPACK_NAME_SIZE];
    char path[SAVE_PATH_MAX];
    int i;

    wipe(ROOT);
    CHECK_EQ_INT(texpack_list(ROOT, names, TEXPACK_MAX), 0); /* no packs folder */
    put_pack("zeta", NULL, 0, 0);
    put_pack("Alpha", NULL, 0, 0);
    put_pack("beta", NULL, 0, 0);
    put_pack("Mid", NULL, 0, 0);
    put_pack("bad name", NULL, 0, 0); /* not listed: a space */
    put_pack("x.y", NULL, 0, 0);
    snprintf(path, sizeof path, ROOT "/packs/plainfile");
    CHECK_EQ_INT(file_write(path, (const uint8_t *)"x", 1), 1); /* a file, not a folder */
    CHECK_EQ_INT(texpack_list(ROOT, names, TEXPACK_MAX), 4);
    CHECK_EQ_INT(strcmp(names[0], "Alpha") || strcmp(names[1], "beta") ||
                 strcmp(names[2], "Mid") || strcmp(names[3], "zeta"), 0); /* case ignored */
    /* At most cap, the first by name. */
    CHECK_EQ_INT(texpack_list(ROOT, names, 2), 2);
    CHECK_EQ_INT(strcmp(names[0], "Alpha") || strcmp(names[1], "beta"), 0);
    CHECK_EQ_INT(texpack_list(ROOT, names, 1), 1);
    CHECK_EQ_INT(strcmp(names[0], "Alpha"), 0);
    CHECK_EQ_INT(texpack_list(ROOT, names, 0), 0);
    /* More than TEXPACK_MAX: the first eight by name (m1 .. m8 before Mid). */
    for (i = 0; i < TEXPACK_MAX; i++) {
        snprintf(path, sizeof path, "m%d", TEXPACK_MAX - i);
        put_pack(path, NULL, 0, 0);
    }
    CHECK_EQ_INT(texpack_list(ROOT, names, TEXPACK_MAX), TEXPACK_MAX);
    CHECK_EQ_INT(strcmp(names[0], "Alpha") || strcmp(names[1], "beta") ||
                 strcmp(names[2], "m1") || strcmp(names[7], "m6"), 0);
}

static void test_overlay(void)
{
    int t, kept = 0;

    for (t = 0; t < TEXELS; t++)
        s_atlas[t] = 0x11223344u;
    memset(s_pic, 0, sizeof s_pic);
    fill_tile(s_pic, 0, 0xFF0000FFu);
    *texel(s_pic, 17, 15, 15) = 0x00000001u; /* one texel barely there: the whole tile */
    fill_tile(s_pic, 40, 0xFFFFFF00u);       /* colour, but see-through: kept */
    fill_tile(s_pic, TILES - 1, 0x0000FF80u);
    CHECK_EQ_INT(texpack_overlay(s_atlas, s_pic), 3);
    CHECK_EQ_INT(same_tile(s_atlas, s_pic, 0) && same_tile(s_atlas, s_pic, 17), 1);
    CHECK_EQ_INT(*texel(s_atlas, 17, 0, 0), 0u); /* its clear texels too */
    CHECK_EQ_INT(same_tile(s_atlas, s_pic, TILES - 1), 1);
    for (t = 0; t < TEXELS; t++)
        kept += s_atlas[t] == 0x11223344u;
    CHECK_EQ_INT(kept, TEXELS - 3 * BLOCKTEX_TILE * BLOCKTEX_TILE);
    CHECK_EQ_INT(*texel(s_atlas, 40, 3, 3), 0x11223344u);
}

/* After a pack that failed: the game's own picture, whole. */
static int own(void)
{
    return memcmp(s_atlas, s_ref, sizeof s_ref) == 0;
}

static void test_build(void)
{
    int t, changed = 0;

    blocktex_build(s_ref);
    wipe(ROOT);
    memset(s_atlas, 0x77, sizeof s_atlas);
    CHECK_EQ_INT(texpack_build(ROOT, "", s_atlas), TEXPACK_BUILTIN);
    CHECK_EQ_INT(own(), 1);
    /* A pack: tile 1 red, tile 200 half see-through blue, the rest clear. */
    memset(s_pic, 0, sizeof s_pic);
    fill_tile(s_pic, 1, 0xFF0000FFu);
    fill_tile(s_pic, 200, 0x0000FF80u);
    put_pack("red", s_pic, BLOCKTEX_SIZE, BLOCKTEX_SIZE);
    CHECK_EQ_INT(texpack_build(ROOT, "red", s_atlas), TEXPACK_LOADED);
    CHECK_EQ_INT(same_tile(s_atlas, s_pic, 1) && same_tile(s_atlas, s_pic, 200), 1);
    for (t = 0; t < TILES; t++)
        changed += !same_tile(s_atlas, s_ref, t);
    CHECK_EQ_INT(changed, 2); /* every other tile the game's own */
    /* Each failure leaves the game's own picture, whole. */
    CHECK_EQ_INT(texpack_build(ROOT, "nothere", s_atlas), TEXPACK_MISSING);
    CHECK_EQ_INT(own(), 1);
    put_pack("empty", NULL, 0, 0);
    texpack_build(ROOT, "red", s_atlas);
    CHECK_EQ_INT(texpack_build(ROOT, "empty", s_atlas), TEXPACK_MISSING);
    CHECK_EQ_INT(own(), 1);
    texpack_build(ROOT, "red", s_atlas);
    CHECK_EQ_INT(texpack_build(ROOT, "../packs/red", s_atlas), TEXPACK_MISSING);
    CHECK_EQ_INT(own(), 1);
    put_pack("small", s_pic, 128, 128); /* the first 128 x 128 of it */
    texpack_build(ROOT, "red", s_atlas);
    CHECK_EQ_INT(texpack_build(ROOT, "small", s_atlas), TEXPACK_WRONG_SIZE);
    CHECK_EQ_INT(own(), 1);
    put_pack("wide", s_pic, 257, 16);
    CHECK_EQ_INT(texpack_build(ROOT, "wide", s_atlas), TEXPACK_WRONG_SIZE);
    CHECK_EQ_INT(own(), 1);
    put_pack("junk", NULL, 0, 0);
    put_file("junk", (const uint8_t *)"not a picture", 13);
    texpack_build(ROOT, "red", s_atlas);
    CHECK_EQ_INT(texpack_build(ROOT, "junk", s_atlas), TEXPACK_BAD);
    CHECK_EQ_INT(own(), 1);
    put_file("junk", s_big, 0);
    CHECK_EQ_INT(texpack_build(ROOT, "junk", s_atlas), TEXPACK_BAD);
    /* A good file cut short, and one with a byte spoilt late in it. */
    put_pack("cut", s_pic, BLOCKTEX_SIZE, BLOCKTEX_SIZE);
    {
        size_t n = png_encode_rgba(s_pic, BLOCKTEX_SIZE, BLOCKTEX_SIZE, s_png, sizeof s_png);

        put_file("cut", s_png, n - 100);
        texpack_build(ROOT, "red", s_atlas);
        CHECK_EQ_INT(texpack_build(ROOT, "cut", s_atlas), TEXPACK_BAD);
        CHECK_EQ_INT(own(), 1);
        s_png[n - 5000] ^= 0x40;
        put_file("cut", s_png, n);
        texpack_build(ROOT, "red", s_atlas);
        CHECK_EQ_INT(texpack_build(ROOT, "cut", s_atlas), TEXPACK_BAD);
        CHECK_EQ_INT(own(), 1);
    }
    /* Past TEXPACK_FILE_MAX bytes: too big, not read; at it, read. */
    put_pack("huge", NULL, 0, 0);
    put_file("huge", s_big, sizeof s_big);
    texpack_build(ROOT, "red", s_atlas);
    CHECK_EQ_INT(texpack_build(ROOT, "huge", s_atlas), TEXPACK_TOO_BIG);
    CHECK_EQ_INT(own(), 1);
    put_file("huge", s_big, TEXPACK_FILE_MAX);
    CHECK_EQ_INT(texpack_build(ROOT, "huge", s_atlas), TEXPACK_BAD);
}

static void test_template(void)
{
    char names[TEXPACK_MAX][TEXPACK_NAME_SIZE];
    long n;
    int w = 0, h = 0;

    blocktex_build(s_ref);
    wipe(ROOT);
    CHECK_EQ_INT(texpack_write_template(ROOT), TEXPACK_SAVED);
    CHECK_EQ_INT(texpack_list(ROOT, names, TEXPACK_MAX), 1);
    CHECK_EQ_INT(strcmp(names[0], TEXPACK_TEMPLATE), 0);
    /* Its picture is the game's own, texel for texel. */
    n = file_read(ROOT "/packs/template/atlas.png", s_png, sizeof s_png);
    CHECK_EQ_INT(n > 0 && n <= TEXPACK_FILE_MAX, 1);
    CHECK_EQ_INT(png_decode(s_png, (size_t)n, s_pic, BLOCKTEX_SIZE, BLOCKTEX_SIZE, &w, &h),
                 PNG_OK);
    CHECK_EQ_INT(w == BLOCKTEX_SIZE && h == BLOCKTEX_SIZE, 1);
    CHECK_EQ_INT(memcmp(s_pic, s_ref, sizeof s_ref), 0);
    /* Chosen as a pack, it gives the game's own picture. */
    memset(s_atlas, 0, sizeof s_atlas);
    CHECK_EQ_INT(texpack_build(ROOT, TEXPACK_TEMPLATE, s_atlas), TEXPACK_LOADED);
    CHECK_EQ_INT(own(), 1);
    /* Written again over itself: fine. Where no folder can be made (a
     * file in the way): not saved. */
    CHECK_EQ_INT(texpack_write_template(ROOT), TEXPACK_SAVED);
    wipe(ROOT "/packs");
    CHECK_EQ_INT(file_write(ROOT "/packs", (const uint8_t *)"x", 1), 1);
    CHECK_EQ_INT(texpack_write_template(ROOT), TEXPACK_NOT_SAVED);
    wipe(ROOT);
}

/* The page's words: the font's letters only, short enough for the page. */
static void test_words(void)
{
    int st;
    size_t i;

    for (st = 0; st < TEXPACK_STATUSES; st++) {
        const char *t = texpack_status_text(st);
        int ok = strlen(t) > 0 && strlen(t) <= 25;

        for (i = 0; t[i] != '\0'; i++)
            ok &= (t[i] >= 'A' && t[i] <= 'Z') || (t[i] >= '0' && t[i] <= '9') || t[i] == '-' ||
                  t[i] == ' ';
        CHECK_EQ_INT(ok, 1);
    }
    CHECK_EQ_INT(strcmp(texpack_status_text(TEXPACK_BAD), "BAD PNG - BUILT-IN"), 0);
    CHECK_EQ_INT(strcmp(texpack_status_text(-1), "") || strcmp(texpack_status_text(99), ""), 0);
}

void test_texpack(void)
{
    test_names();
    test_list();
    test_overlay();
    test_build();
    test_template();
    test_words();
}
