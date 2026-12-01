#include <string.h>

#include "blocktex.h"
#include "font.h"
#include "png.h"
#include "save.h"
#include "save_internal.h"
#include "save_io.h"
#include "settings.h"
#include "test.h"
#include "test_backup_files.h"

/* Row 7-12: the pack chosen kept in settings.dat (version 6, after
 * version 5's bytes; versions 1 to 5 still read, as the game's own
 * textures), and the settings screen's
 * TEXTURES page: BUILT-IN, the packs found, MAKE TEMPLATE; Up and Down
 * choose, A or a tap uses, B or a tap off the rows goes back, and what
 * each asks for done by settings_pack_apply() on a folder of the tests'
 * own under build-host. */

#define ROOT "build-host/packpage"
#define BW 320
#define BH 240
#define PACK_AT 29

static uint32_t s_atlas[BLOCKTEX_SIZE * BLOCKTEX_SIZE], s_ref[BLOCKTEX_SIZE * BLOCKTEX_SIZE];
static unsigned char s_pic[BW * BH * 3], s_pic2[BW * BH * 3];

static void kept_from_init(SaveSettings *k)
{
    Settings s;

    settings_init(&s);
    memset(k, 0, sizeof *k);
    settings_keep(&s, k);
    k->last = 2;
}

/* k packed, its byte at changed to v (resealed): does it read? */
static int reads_with(const SaveSettings *k, int at, int v, SaveSettings *out)
{
    uint8_t buf[SAVE_SETTINGS_SIZE];

    save_settings_pack(k, buf);
    buf[at] = (uint8_t)v;
    seal_as(buf, SAVE_SETTINGS_SIZE, "BS2S", 7u);
    return save_settings_unpack(buf, SAVE_SETTINGS_SIZE, out);
}

static void test_file(void)
{
    SaveSettings k, out;
    uint8_t buf[SAVE_SETTINGS_SIZE];
    int i, zeros = 0;

    kept_from_init(&k);
    CHECK_EQ_INT(k.pack[0], '\0');
    strcpy(k.pack, "Stone-Age_2");
    save_settings_pack(&k, buf);
    CHECK_EQ_INT(memcmp(buf + 4, "\7\0\0\0", 4), 0); /* version 7 (row 7-09) */
    CHECK_EQ_INT(memcmp(buf + PACK_AT, "Stone-Age_2", 11), 0);
    for (i = 11; i < SAVE_PACK_MAX; i++)
        zeros += buf[PACK_AT + i] == 0;
    CHECK_EQ_INT(zeros, SAVE_PACK_MAX - 11);
    memset(&out, 0x55, sizeof out);
    CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE, &out), 1);
    CHECK_EQ_INT(strcmp(out.pack, "Stone-Age_2"), 0);
    CHECK_EQ_INT(out.last == 2 && memcmp(out.keys, k.keys, sizeof k.keys) == 0, 1);
    /* Sixteen characters, the most: all of it, no end byte in the file. */
    strcpy(k.pack, "ABCDEFGHIJKLMNOP");
    save_settings_pack(&k, buf);
    CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE, &out), 1);
    CHECK_EQ_INT(strcmp(out.pack, "ABCDEFGHIJKLMNOP"), 0);
    /* A name that would not read back is written as the game's own: one
     * with a space, one with no end. */
    strcpy(k.pack, "a b");
    save_settings_pack(&k, buf);
    CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE, &out) && out.pack[0] == '\0', 1);
    memset(k.pack, 'q', sizeof k.pack);
    save_settings_pack(&k, buf);
    CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE, &out) && out.pack[0] == '\0', 1);
    /* A file whose name is not one, or has more after its end: refused. */
    strcpy(k.pack, "ab");
    CHECK_EQ_INT(reads_with(&k, PACK_AT + 1, 'Z', &out), 1);
    CHECK_EQ_INT(strcmp(out.pack, "aZ"), 0);
    CHECK_EQ_INT(reads_with(&k, PACK_AT + 1, '.', &out), 0);
    CHECK_EQ_INT(reads_with(&k, PACK_AT + 1, 0x80, &out), 0);
    CHECK_EQ_INT(reads_with(&k, PACK_AT + 5, 'x', &out), 0);
    CHECK_EQ_INT(reads_with(&k, PACK_AT + SAVE_PACK_MAX - 1, 1, &out), 0);
    k.pack[0] = '\0';
    CHECK_EQ_INT(reads_with(&k, PACK_AT + 3, 'x', &out), 0);
    /* Through the file on a card's folder and back. */
    wipe(ROOT);
    CHECK_EQ_INT(save_make_dirs(ROOT), 1);
    strcpy(k.pack, "mine");
    CHECK_EQ_INT(save_settings_write(ROOT, &k), 1);
    memset(&out, 0, sizeof out);
    CHECK_EQ_INT(save_settings_read(ROOT, &out), 1);
    CHECK_EQ_INT(strcmp(out.pack, "mine"), 0);
}

/* Files saved before row 7-12 read, the game's own textures in use. */
static void test_old_files(void)
{
    SaveSettings k, out;
    uint8_t buf[SAVE_SETTINGS_SIZE];

    kept_from_init(&k);
    strcpy(k.pack, "mine");
    save_settings_pack(&k, buf);
    seal_as(buf, SAVE_SETTINGS_SIZE_V5, "BS2S", 5u); /* row 7-13's */
    strcpy(out.pack, "junk");
    CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE_V5, &out), 1);
    CHECK_EQ_INT(out.pack[0] == '\0' && out.last == 2, 1);
    save_settings_pack(&k, buf);
    seal_as(buf, SAVE_SETTINGS_SIZE_V4, "BS2S", 4u); /* row 7-08's */
    strcpy(out.pack, "junk");
    CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE_V4, &out), 1);
    CHECK_EQ_INT(out.pack[0] == '\0' && out.last == 2, 1);
    save_settings_pack(&k, buf);
    seal_as(buf, SAVE_SETTINGS_SIZE_V3, "BS2S", 3u);
    strcpy(out.pack, "junk");
    CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE_V3, &out), 1);
    CHECK_EQ_INT(out.pack[0] == '\0' && out.last == 2, 1);
    CHECK_EQ_INT(memcmp(out.keys, k.keys, sizeof k.keys), 0);
    save_settings_pack(&k, buf);
    seal_as(buf, SAVE_SETTINGS_SIZE_V2, "BS2S", 2u);
    strcpy(out.pack, "junk");
    CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE_V2, &out), 1);
    CHECK_EQ_INT(out.pack[0], '\0');
    save_settings_pack(&k, buf);
    seal_as(buf, SAVE_SETTINGS_SIZE_V1, "BS2S", 1u);
    strcpy(out.pack, "junk");
    CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE_V1, &out), 1);
    CHECK_EQ_INT(out.pack[0], '\0');
    /* The sizes and versions must agree. */
    save_settings_pack(&k, buf);
    seal_as(buf, SAVE_SETTINGS_SIZE_V3, "BS2S", 4u);
    CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE_V3, &out), 0);
    seal_as(buf, SAVE_SETTINGS_SIZE, "BS2S", 3u);
    CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE, &out), 0);
}

static void test_keep_take(void)
{
    Settings s;
    SaveSettings k;

    settings_init(&s);
    CHECK_EQ_INT(s.pack[0] == '\0' && s.pack_status == TEXPACK_BUILTIN && !s.pack_page, 1);
    strcpy(s.pack, "mine");
    settings_keep(&s, &k);
    CHECK_EQ_INT(strcmp(k.pack, "mine"), 0);
    settings_init(&s);
    settings_take(&s, &k);
    CHECK_EQ_INT(strcmp(s.pack, "mine"), 0);
    strcpy(k.pack, "a/b"); /* not a name: the one in use stays */
    settings_take(&s, &k);
    CHECK_EQ_INT(strcmp(s.pack, "mine"), 0);
    memset(k.pack, 'z', sizeof k.pack);
    settings_take(&s, &k);
    CHECK_EQ_INT(strcmp(s.pack, "mine"), 0);
    k.pack[0] = '\0';
    settings_take(&s, &k);
    CHECK_EQ_INT(s.pack[0], '\0');
}

/* ROOT with packs beta (no picture) and Alpha (tile 3 red). */
static void make_packs(void)
{
    static uint32_t pic[BLOCKTEX_SIZE * BLOCKTEX_SIZE];
    static uint8_t png[270000];
    size_t n;
    int y;

    wipe(ROOT);
    CHECK_EQ_INT(save_make_dirs(ROOT "/packs/beta") && save_make_dirs(ROOT "/packs/Alpha"), 1);
    memset(pic, 0, sizeof pic);
    for (y = 0; y < BLOCKTEX_TILE; y++)
        memset(pic + y * BLOCKTEX_SIZE + 3 * BLOCKTEX_TILE, 0xFF, BLOCKTEX_TILE * 4);
    n = png_encode_rgba(pic, BLOCKTEX_SIZE, BLOCKTEX_SIZE, png, sizeof png);
    CHECK_EQ_INT(file_write(ROOT "/packs/Alpha/atlas.png", png, n), 1);
}

static int own(void)
{
    return memcmp(s_atlas, s_ref, sizeof s_ref) == 0;
}

static void test_page(void)
{
    Settings s;
    char text[TEXPACK_NAME_SIZE];

    blocktex_build(s_ref);
    make_packs();
    settings_init(&s);
    s.open = true;
    /* A on TEXTURES opens the page, which asks for the packs. */
    s.row = SETTINGS_TEXTURES;
    CHECK_EQ_INT(settings_press(&s), 0);
    CHECK_EQ_INT(s.pack_page && s.pack_ask == SETTINGS_PACK_SCAN && s.pack_row == 0, 1);
    settings_move(&s, -3); /* the list under it stays put */
    CHECK_EQ_INT(s.row, SETTINGS_TEXTURES);
    CHECK_EQ_INT(settings_pack_apply(&s, ROOT, s_atlas), 0);
    CHECK_EQ_INT(s.pack_ask, SETTINGS_PACK_NONE);
    CHECK_EQ_INT(s.pack_count == 2 && settings_pack_rows(&s) == 4, 1);
    settings_pack_row_text(&s, 0, text);
    CHECK_EQ_INT(strcmp(text, "BUILT-IN"), 0);
    settings_pack_row_text(&s, 1, text);
    CHECK_EQ_INT(strcmp(text, "ALPHA"), 0);
    settings_pack_row_text(&s, 2, text);
    CHECK_EQ_INT(strcmp(text, "BETA"), 0);
    settings_pack_row_text(&s, 3, text);
    CHECK_EQ_INT(strcmp(text, "MAKE TEMPLATE"), 0);
    CHECK_EQ_INT(settings_pack_in_use(&s, 0) && !settings_pack_in_use(&s, 1), 1);
    /* Up at the top stays; Down to Alpha; A uses it, read at once. */
    CHECK_EQ_INT(settings_key(&s, KEYMAP_BIT_DUP), 0);
    CHECK_EQ_INT(s.pack_row, 0);
    settings_key(&s, KEYMAP_BIT_DDOWN);
    CHECK_EQ_INT(s.pack_row, 1);
    settings_key(&s, KEYMAP_BIT_A);
    CHECK_EQ_INT(strcmp(s.pack, "Alpha") == 0 && s.pack_ask == SETTINGS_PACK_USE, 1);
    CHECK_EQ_INT(settings_pack_apply(&s, ROOT, s_atlas), 1);
    CHECK_EQ_INT(s.pack_status, TEXPACK_LOADED);
    CHECK_EQ_INT(s_atlas[3 * BLOCKTEX_TILE] == 0xFFFFFFFFu && !own(), 1);
    CHECK_EQ_INT(settings_pack_in_use(&s, 1) && !settings_pack_in_use(&s, 0), 1);
    /* beta has no picture: chosen, but the game's own shown, and why. */
    settings_key(&s, KEYMAP_BIT_DDOWN | KEYMAP_BIT_A);
    CHECK_EQ_INT(settings_pack_apply(&s, ROOT, s_atlas), 1);
    CHECK_EQ_INT(strcmp(s.pack, "beta") == 0 && s.pack_status == TEXPACK_MISSING && own(), 1);
    CHECK_EQ_INT(settings_pack_in_use(&s, 2), 1);
    /* Down stops at MAKE TEMPLATE; A there writes it and lists it. */
    settings_key(&s, KEYMAP_BIT_DDOWN);
    settings_key(&s, KEYMAP_BIT_DDOWN);
    CHECK_EQ_INT(s.pack_row, 3);
    settings_key(&s, KEYMAP_BIT_A);
    CHECK_EQ_INT(s.pack_ask, SETTINGS_PACK_TEMPLATE);
    CHECK_EQ_INT(settings_pack_apply(&s, ROOT, s_atlas), 0);
    CHECK_EQ_INT(s.pack_status == TEXPACK_SAVED && s.pack_count == 3, 1);
    CHECK_EQ_INT(s.pack_row == 4 && strcmp(s.pack, "beta") == 0, 1);
    CHECK_EQ_INT(strcmp(s.packs[2], TEXPACK_TEMPLATE), 0);
    /* BUILT-IN by touch: the game's own. */
    texpack_build(ROOT, "Alpha", s_atlas);
    CHECK_EQ_INT(settings_pack_row_at(&s, SETTINGS_PACK_Y0 - 1), -1);
    CHECK_EQ_INT(settings_pack_row_at(&s, SETTINGS_PACK_Y0 + SETTINGS_PACK_H), 1);
    CHECK_EQ_INT(settings_pack_row_at(&s, SETTINGS_PACK_Y0 + 5 * SETTINGS_PACK_H), -1);
    CHECK_EQ_INT(settings_touch(&s, 40, SETTINGS_PACK_Y0 + 2), 0);
    CHECK_EQ_INT(s.pack_page && s.pack_row == 0 && s.pack[0] == '\0', 1);
    CHECK_EQ_INT(settings_pack_apply(&s, ROOT, s_atlas), 1);
    CHECK_EQ_INT(s.pack_status == TEXPACK_BUILTIN && own(), 1);
    CHECK_EQ_INT(settings_pack_apply(&s, ROOT, s_atlas), 0); /* asked once */
    /* A tap below the rows goes back to the list; B too. */
    settings_touch(&s, 40, SETTINGS_PACK_Y0 + 5 * SETTINGS_PACK_H + 2);
    CHECK_EQ_INT(s.pack_page == false && s.open && s.row == SETTINGS_TEXTURES, 1);
    settings_press(&s);
    CHECK_EQ_INT(s.pack_page, 1);
    settings_key(&s, KEYMAP_BIT_B);
    CHECK_EQ_INT(s.pack_page, 0);
    /* Opened with a pack in use: on its row once found. */
    strcpy(s.pack, "template");
    settings_press(&s);
    settings_pack_apply(&s, ROOT, s_atlas);
    CHECK_EQ_INT(s.pack_row == 3 && settings_pack_in_use(&s, 3), 1);
    /* A pack no longer there: BUILT-IN chosen, no row ON. */
    strcpy(s.pack, "gone");
    settings_pack_open(&s);
    settings_pack_apply(&s, ROOT, s_atlas);
    CHECK_EQ_INT(s.pack_row == 0 && !settings_pack_in_use(&s, 0), 1);
    /* Fewer packs than the row chosen: the last row. */
    s.pack_row = 4;
    wipe(ROOT);
    settings_pack_scan(&s, ROOT);
    CHECK_EQ_INT(s.pack_count == 0 && s.pack_row == 1, 1);
    /* SELECT shuts the screen and the page. */
    settings_toggle(&s);
    CHECK_EQ_INT(s.open || s.pack_page, 0);
    /* Keys and touches do nothing to a shut page. */
    s.pack_ask = SETTINGS_PACK_NONE;
    settings_pack_key(&s, KEYMAP_BIT_A);
    settings_pack_touch(&s, 40, SETTINGS_PACK_Y0 + 2);
    CHECK_EQ_INT(s.pack_ask, SETTINGS_PACK_NONE);
}

/* How many pixels in [x0, x1) x [y0, y1) are (r, g, b). */
static int lit(const unsigned char *p, int x0, int y0, int x1, int y1, int r, int g, int b)
{
    int x, y, n = 0;

    for (y = y0; y < y1; y++)
        for (x = x0; x < x1; x++) {
            const unsigned char *q = p + (x * BH + (BH - 1 - y)) * 3; /* framebuffer.h */

            n += q[0] == b && q[1] == g && q[2] == r;
        }
    return n;
}

static void test_draw(void)
{
    Settings s;
    int y1 = SETTINGS_PACK_Y0 + SETTINGS_PACK_H, y2 = y1 + SETTINGS_PACK_H;

    settings_init(&s);
    s.open = s.pack_page = true;
    s.pack_count = 2;
    strcpy(s.packs[0], "alpha");
    strcpy(s.packs[1], "beta");
    strcpy(s.pack, "beta");
    s.pack_row = 1;
    s.pack_status = TEXPACK_LOADED;
    settings_draw_bgr8(s_pic, BW, BH, &s);
    /* The chosen row gold, the others not; ON by beta's, at the right. */
    CHECK_EQ_INT(lit(s_pic, 0, y1, BW, y2, SETTINGS_GOLD_R, SETTINGS_GOLD_G, SETTINGS_GOLD_B) > 0,
                 1);
    CHECK_EQ_INT(lit(s_pic, 0, y2, BW, BH, SETTINGS_GOLD_R, SETTINGS_GOLD_G, SETTINGS_GOLD_B), 0);
    CHECK_EQ_INT(lit(s_pic, 0, y2, SETTINGS_PACK_ON_X, y2 + SETTINGS_PACK_H, 255, 255, 255) > 0, 1);
    CHECK_EQ_INT(lit(s_pic, SETTINGS_PACK_ON_X, 0, BW, BH, 255, 255, 255), 0);
    CHECK_EQ_INT(lit(s_pic, 200, y1, BW, y2, 255, 255, 255), 0); /* no ON on alpha's */
    /* What the last try did, under the rows. */
    CHECK_EQ_INT(lit(s_pic, 0, SETTINGS_PACK_STATUS_Y, BW, SETTINGS_PACK_STATUS_Y + FONT_H * 2,
                     255, 255, 255) > 0, 1);
    s.pack_status = TEXPACK_BAD;
    settings_draw_bgr8(s_pic2, BW, BH, &s);
    CHECK_EQ_INT(memcmp(s_pic, s_pic2, sizeof s_pic) != 0, 1);
    {
        int x, same = 1; /* columns run bottom to top: the rows above the status */

        for (x = 0; x < BW; x++)
            same &= memcmp(s_pic + (x * BH + BH - SETTINGS_PACK_STATUS_Y) * 3,
                           s_pic2 + (x * BH + BH - SETTINGS_PACK_STATUS_Y) * 3,
                           SETTINGS_PACK_STATUS_Y * 3) == 0;
        CHECK_EQ_INT(same, 1);
    }
    /* Shut, it is the list again. */
    s.pack_page = false;
    settings_draw_bgr8(s_pic2, BW, BH, &s);
    CHECK_EQ_INT(memcmp(s_pic, s_pic2, sizeof s_pic) != 0, 1);
    /* The list's last row is named TEXTURES, in gold when chosen. */
    s.row = SETTINGS_TEXTURES;
    settings_draw_bgr8(s_pic2, BW, BH, &s);
    memset(s_pic, 0, sizeof s_pic);
    {
        int y0 = SETTINGS_ROW_Y0 + SETTINGS_TEXTURES * SETTINGS_ROW_H;
        int ty = y0 + (SETTINGS_ROW_H - FONT_H * 2) / 2, x1 = SETTINGS_LABEL_X + 120;

        font_draw_bgr8(s_pic, BW, BH, SETTINGS_LABEL_X, ty, "TEXTURES", 2, SETTINGS_GOLD_R,
                       SETTINGS_GOLD_G, SETTINGS_GOLD_B);
        CHECK_EQ_INT(lit(s_pic2, 0, y0, x1, y0 + SETTINGS_ROW_H, SETTINGS_GOLD_R, SETTINGS_GOLD_G,
                         SETTINGS_GOLD_B),
                     lit(s_pic, 0, y0, x1, y0 + SETTINGS_ROW_H, SETTINGS_GOLD_R, SETTINGS_GOLD_G,
                         SETTINGS_GOLD_B));
        CHECK_EQ_INT(lit(s_pic, 0, y0, x1, y0 + SETTINGS_ROW_H, SETTINGS_GOLD_R, SETTINGS_GOLD_G,
                         SETTINGS_GOLD_B) > 0, 1);
    }
}

void test_pack_page(void)
{
    test_file();
    test_old_files();
    test_keep_take();
    test_page();
    test_draw();
    wipe(ROOT);
}
