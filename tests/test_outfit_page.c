#include <string.h>

#include "blocktex.h"
#include "font.h"
#include "keymap.h"
#include "outfit.h"
#include "png.h"
#include "save.h"
#include "save_io.h"
#include "settings.h"
#include "skin.h"
#include "test.h"
#include "test_backup_files.h"

/* Row 7-09: the settings screen's CHARACTER row opens the character page;
 * its keys and touches step the look, which is painted into the atlas's
 * skin tiles only when it changed, and always over a texture pack's. The
 * page draws each part, its choice, and the figure flat, front and back. */

#define ROOT "build-host/outfitpage"
#define BW 320
#define BH 240
#define ROW_MID(r) (SETTINGS_OUTFIT_Y0 + (r) * SETTINGS_OUTFIT_H + SETTINGS_OUTFIT_H / 2)
#define LESS_MID (SETTINGS_OUTFIT_LESS_X + SETTINGS_OUTFIT_ARROW_W / 2)
#define MORE_MID (SETTINGS_OUTFIT_MORE_X + SETTINGS_OUTFIT_ARROW_W / 2)
#define CHOICE_MID ((SETTINGS_OUTFIT_LESS_X + SETTINGS_OUTFIT_ARROW_W + SETTINGS_OUTFIT_MORE_X) / 2)

static uint32_t s_atlas[BLOCKTEX_SIZE * BLOCKTEX_SIZE], s_ref[BLOCKTEX_SIZE * BLOCKTEX_SIZE];
static unsigned char s_pic[BW * BH * 3], s_pic2[BW * BH * 3];

static int is_skin_tile(int ax, int ay)
{
    int t = (ay / BLOCKTEX_TILE) * BLOCKTEX_PER_ROW + ax / BLOCKTEX_TILE;

    return t >= TILE_SKIN_HEAD && t <= TILE_SKIN_LIMBS;
}

/* atlas's skin tiles are look's, and every other texel is ref's. */
static int atlas_wrong(const uint32_t *atlas, const uint32_t *ref, const SkinLook *look)
{
    int ax, ay, bad = 0;

    for (ay = 0; ay < BLOCKTEX_SIZE; ay++)
        for (ax = 0; ax < BLOCKTEX_SIZE; ax++) {
            uint32_t v = atlas[ay * BLOCKTEX_SIZE + ax];

            if (!is_skin_tile(ax, ay))
                bad += v != ref[ay * BLOCKTEX_SIZE + ax];
            else
                bad += v != skin_texel(look,
                                       (ay / BLOCKTEX_TILE) * BLOCKTEX_PER_ROW + ax / BLOCKTEX_TILE,
                                       ax % BLOCKTEX_TILE, ay % BLOCKTEX_TILE);
        }
    return bad;
}

static void test_open(void)
{
    Settings s;
    char text[SETTINGS_TEXT];

    settings_init(&s);
    CHECK_EQ_INT(s.outfit_page || s.outfit_row != 0 || s.outfit_changed, 0);
    {
        uint8_t d[OUTFIT_PARTS];

        outfit_default(d);
        CHECK_EQ_INT(memcmp(s.outfit, d, sizeof d), 0);
    }
    /* CHARACTER is the list's last row; its value is OPEN; no step. */
    CHECK_EQ_INT(SETTINGS_OUTFIT, SETTINGS_ROWS - 1);
    CHECK_EQ_INT(SETTINGS_OUTFIT, SETTINGS_TEXTURES + 1);
    settings_value_text(&s, SETTINGS_OUTFIT, text);
    CHECK_EQ_INT(strcmp(text, "OPEN"), 0);
    s.open = true;
    s.row = SETTINGS_OUTFIT;
    CHECK_EQ_INT(settings_step(&s, 1) || settings_step(&s, -1), 0);
    CHECK_EQ_INT(s.outfit_page, 0);
    /* A opens it on its first row; the list's keys then do nothing. */
    s.outfit_row = 4;
    CHECK_EQ_INT(settings_press(&s), 0);
    CHECK_EQ_INT(s.outfit_page == true && s.outfit_row == 0, 1);
    s.row = SETTINGS_VIEW;
    CHECK_EQ_INT(settings_step(&s, 1), 0);
    settings_move(&s, 1);
    CHECK_EQ_INT(s.row == SETTINGS_VIEW && s.view == STREAM_VIEW_DEFAULT, 1);
    CHECK_EQ_INT(settings_press(&s), 0);
    /* B shuts it, back on the list; SELECT shuts everything. */
    CHECK_EQ_INT(settings_key(&s, KEYMAP_BIT_B), 0);
    CHECK_EQ_INT(s.outfit_page == false && s.open, 1);
    settings_outfit_open(&s);
    settings_toggle(&s);
    CHECK_EQ_INT(s.outfit_page || s.open, 0);
    /* A tap anywhere on the CHARACTER row opens it too. */
    settings_toggle(&s);
    s.row = SETTINGS_VIEW;
    CHECK_EQ_INT(settings_touch(&s, 300, SETTINGS_ROW_Y0 + SETTINGS_OUTFIT * SETTINGS_ROW_H + 1),
                 0);
    CHECK_EQ_INT(s.outfit_page == true && s.row == SETTINGS_OUTFIT, 1);
    /* The other pages never open on top of it. */
    CHECK_EQ_INT(s.controls || s.stats_page || s.pack_page, 0);
}

static void test_keys(void)
{
    Settings s;
    uint8_t d[OUTFIT_PARTS];
    int n = outfit_count(OUTFIT_SHIRT);

    outfit_default(d);
    settings_init(&s);
    s.open = true;
    settings_outfit_open(&s);
    /* Up and Down choose, never past the ends; they change nothing. */
    CHECK_EQ_INT(settings_outfit_key(&s, KEYMAP_BIT_DUP), 0);
    CHECK_EQ_INT(s.outfit_row, 0);
    while (s.outfit_row < OUTFIT_PARTS - 1)
        CHECK_EQ_INT(settings_outfit_key(&s, KEYMAP_BIT_DDOWN), 0);
    CHECK_EQ_INT(settings_outfit_key(&s, KEYMAP_BIT_DDOWN), 0);
    CHECK_EQ_INT(s.outfit_row, OUTFIT_PARTS - 1);
    CHECK_EQ_INT(memcmp(s.outfit, d, sizeof d) == 0 && !s.outfit_changed, 1);
    /* Right, A and Left step the chosen part only, round its list. */
    s.outfit_row = OUTFIT_SHIRT;
    CHECK_EQ_INT(settings_outfit_key(&s, KEYMAP_BIT_DRIGHT), 1);
    CHECK_EQ_INT(s.outfit[OUTFIT_SHIRT], (d[OUTFIT_SHIRT] + 1) % n);
    CHECK_EQ_INT(s.outfit_changed, 1);
    CHECK_EQ_INT(settings_outfit_key(&s, KEYMAP_BIT_A), 1);
    CHECK_EQ_INT(s.outfit[OUTFIT_SHIRT], (d[OUTFIT_SHIRT] + 2) % n);
    CHECK_EQ_INT(settings_outfit_key(&s, KEYMAP_BIT_DLEFT), 1);
    CHECK_EQ_INT(settings_outfit_key(&s, KEYMAP_BIT_DLEFT), 1);
    CHECK_EQ_INT(settings_outfit_key(&s, KEYMAP_BIT_DLEFT), 1);
    CHECK_EQ_INT(s.outfit[OUTFIT_SHIRT], (d[OUTFIT_SHIRT] + n - 1) % n);
    s.outfit[OUTFIT_SHIRT] = d[OUTFIT_SHIRT];
    CHECK_EQ_INT(memcmp(s.outfit, d, sizeof d), 0);
    /* Through the settings' own key path (settings_key()). */
    s.outfit_row = OUTFIT_HAIR;
    CHECK_EQ_INT(settings_key(&s, KEYMAP_BIT_DRIGHT), 1);
    CHECK_EQ_INT(s.outfit[OUTFIT_HAIR], (d[OUTFIT_HAIR] + 1) % outfit_count(OUTFIT_HAIR));
    /* Closed, the keys do nothing. */
    s.outfit_page = false;
    CHECK_EQ_INT(settings_outfit_key(&s, KEYMAP_BIT_DRIGHT), 0);
    CHECK_EQ_INT(settings_outfit_touch(&s, MORE_MID, ROW_MID(OUTFIT_HAIR)), 0);
}

static void test_touch(void)
{
    Settings s;
    uint8_t d[OUTFIT_PARTS];
    int r;

    outfit_default(d);
    settings_init(&s);
    s.open = true;
    settings_outfit_open(&s);
    CHECK_EQ_INT(settings_outfit_row_at(SETTINGS_OUTFIT_Y0 - 1), -1);
    for (r = 0; r < OUTFIT_PARTS; r++) {
        CHECK_EQ_INT(settings_outfit_row_at(SETTINGS_OUTFIT_Y0 + r * SETTINGS_OUTFIT_H), r);
        CHECK_EQ_INT(settings_outfit_row_at(SETTINGS_OUTFIT_Y0 + (r + 1) * SETTINGS_OUTFIT_H - 1), r);
    }
    CHECK_EQ_INT(settings_outfit_row_at(SETTINGS_OUTFIT_Y0 + OUTFIT_PARTS * SETTINGS_OUTFIT_H), -1);
    CHECK_EQ_INT(SETTINGS_OUTFIT_Y0 + OUTFIT_PARTS * SETTINGS_OUTFIT_H <= SETTINGS_HINT_Y, 1);
    /* A tap on a name only chooses; on the right box, steps up; left, down; the choice, up. */
    CHECK_EQ_INT(settings_outfit_touch(&s, 20, ROW_MID(OUTFIT_EYES)), 0);
    CHECK_EQ_INT(s.outfit_row == OUTFIT_EYES && memcmp(s.outfit, d, sizeof d) == 0, 1);
    CHECK_EQ_INT(settings_outfit_touch(&s, MORE_MID, ROW_MID(OUTFIT_TROUSERS)), 1);
    CHECK_EQ_INT(s.outfit_row, OUTFIT_TROUSERS);
    CHECK_EQ_INT(s.outfit[OUTFIT_TROUSERS], (d[OUTFIT_TROUSERS] + 1) % outfit_count(OUTFIT_TROUSERS));
    CHECK_EQ_INT(settings_outfit_touch(&s, LESS_MID, ROW_MID(OUTFIT_TROUSERS)), 1);
    CHECK_EQ_INT(s.outfit[OUTFIT_TROUSERS], d[OUTFIT_TROUSERS]);
    CHECK_EQ_INT(settings_outfit_touch(&s, LESS_MID, ROW_MID(OUTFIT_SKIN)), 1);
    CHECK_EQ_INT(s.outfit[OUTFIT_SKIN],
                 (d[OUTFIT_SKIN] + outfit_count(OUTFIT_SKIN) - 1) % outfit_count(OUTFIT_SKIN));
    CHECK_EQ_INT(settings_outfit_touch(&s, CHOICE_MID, ROW_MID(OUTFIT_STYLE)), 1);
    CHECK_EQ_INT(s.outfit[OUTFIT_STYLE], 1);
    /* The figure: only chooses. Through settings_touch() as well. */
    CHECK_EQ_INT(settings_touch(&s, SETTINGS_OUTFIT_FIG_X + 10, ROW_MID(OUTFIT_SHOES)), 0);
    CHECK_EQ_INT(s.outfit_row == OUTFIT_SHOES && s.outfit[OUTFIT_SHOES] == d[OUTFIT_SHOES], 1);
    /* Off the rows: the page shuts, nothing changed. */
    CHECK_EQ_INT(settings_outfit_touch(&s, MORE_MID, SETTINGS_HINT_Y + 2), 0);
    CHECK_EQ_INT(s.outfit_page == false && s.open, 1);
}

/* Painted only when changed; a texture pack's skin tiles lose to the look. */
static void test_paint(void)
{
    static uint32_t pic[BLOCKTEX_SIZE * BLOCKTEX_SIZE];
    static uint8_t png[270000];
    Settings s;
    SkinLook look;
    size_t n;
    int i;

    blocktex_build(s_ref);
    settings_init(&s);
    s.open = true;
    memcpy(s_atlas, s_ref, sizeof s_atlas);
    CHECK_EQ_INT(settings_outfit_apply(&s, s_atlas), 0); /* nothing changed yet */
    CHECK_EQ_INT(memcmp(s_atlas, s_ref, sizeof s_atlas), 0);
    settings_outfit_open(&s);
    s.outfit_row = OUTFIT_SHIRT;
    settings_outfit_key(&s, KEYMAP_BIT_DRIGHT);
    s.outfit_row = OUTFIT_STYLE;
    settings_outfit_key(&s, KEYMAP_BIT_DRIGHT);
    CHECK_EQ_INT(settings_outfit_apply(&s, s_atlas), 1);
    CHECK_EQ_INT(s.outfit_changed, 0);
    outfit_look(s.outfit, &look);
    CHECK_EQ_INT(atlas_wrong(s_atlas, s_ref, &look), 0);
    CHECK_EQ_INT(memcmp(s_atlas, s_ref, sizeof s_atlas) != 0, 1);
    CHECK_EQ_INT(settings_outfit_apply(&s, s_atlas), 0); /* once */
    /* A pack whose every tile is solid red: the look still wins its tiles. */
    wipe(ROOT);
    CHECK_EQ_INT(save_make_dirs(ROOT "/packs/red"), 1);
    for (i = 0; i < BLOCKTEX_SIZE * BLOCKTEX_SIZE; i++)
        pic[i] = 0xFF0000FFu;
    n = png_encode_rgba(pic, BLOCKTEX_SIZE, BLOCKTEX_SIZE, png, sizeof png);
    CHECK_EQ_INT(file_write(ROOT "/packs/red/atlas.png", png, n), 1);
    strcpy(s.pack, "red");
    s.pack_ask = SETTINGS_PACK_USE;
    CHECK_EQ_INT(settings_pack_apply(&s, ROOT, s_atlas), 1);
    CHECK_EQ_INT(s.pack_status, TEXPACK_LOADED);
    CHECK_EQ_INT(atlas_wrong(s_atlas, pic, &look), 0);
    /* With the pack on, a change of look still paints only the skin tiles. */
    s.outfit_row = OUTFIT_SKIN;
    settings_outfit_key(&s, KEYMAP_BIT_DRIGHT);
    CHECK_EQ_INT(settings_outfit_apply(&s, s_atlas), 1);
    outfit_look(s.outfit, &look);
    CHECK_EQ_INT(atlas_wrong(s_atlas, pic, &look), 0);
    /* settings_outfit_paint() paints whatever was there. */
    memset(s_atlas, 0, sizeof s_atlas);
    memset(pic, 0, sizeof pic);
    settings_outfit_paint(&s, s_atlas);
    CHECK_EQ_INT(atlas_wrong(s_atlas, pic, &look), 0);
    wipe(ROOT);
}

/* Pixel (x, y) of a picture kept as fb_put_bgr8() keeps it. */
static const unsigned char *px(const unsigned char *pic, int x, int y)
{
    return pic + (x * BH + (BH - 1 - y)) * 3;
}

/* The figure's texel (x, y) of the front (back 1) as drawn: its colour. */
static const unsigned char *fig_at(const unsigned char *pic, int back, int x, int y)
{
    int x0 = SETTINGS_OUTFIT_FIG_X + back * SETTINGS_OUTFIT_FIG_STEP + x * SETTINGS_OUTFIT_SCALE + 1;
    int py = SETTINGS_OUTFIT_FIG_Y + y * SETTINGS_OUTFIT_SCALE + 1;

    return px(pic, x0, py);
}

static int fig_is(const unsigned char *pic, int back, int x, int y, uint32_t c)
{
    const unsigned char *p = fig_at(pic, back, x, y);

    return p[2] == (c >> 24) && p[1] == ((c >> 16) & 0xFF) && p[0] == ((c >> 8) & 0xFF);
}

static void test_draw(void)
{
    Settings s;
    SkinLook look;
    int x, y, moved = 0, figure = 0, outside = 0, right;

    settings_init(&s);
    s.open = true;
    settings_outfit_open(&s);
    settings_draw_bgr8(s_pic, BW, BH, &s);
    outfit_look(s.outfit, &look);
    /* The figure, flat: the face, the shirt, a sleeve, a leg, a shoe in front; the back of the head. */
    CHECK_EQ_INT(fig_is(s_pic, 0, 4 + 2, 3, skin_texel(&look, TILE_SKIN_HEAD, 2, 3)), 1);
    CHECK_EQ_INT(fig_is(s_pic, 0, 4 + 3, 8 + 5, skin_texel(&look, TILE_SKIN_BODY, 3, 5)), 1);
    CHECK_EQ_INT(fig_is(s_pic, 0, 1, 8 + 1, skin_texel(&look, TILE_SKIN_LIMBS, 4 + 1, 1)), 1);
    CHECK_EQ_INT(fig_is(s_pic, 0, 13, 8 + 1, skin_texel(&look, TILE_SKIN_LIMBS, 4 + 1, 1)), 1);
    CHECK_EQ_INT(fig_is(s_pic, 0, 5, 20 + 2, skin_texel(&look, TILE_SKIN_LIMBS, 12 + 1, 2)), 1);
    CHECK_EQ_INT(fig_is(s_pic, 0, 9, 20 + 11, skin_texel(&look, TILE_SKIN_LIMBS, 12 + 1, 11)), 1);
    CHECK_EQ_INT(fig_is(s_pic, 1, 4 + 3, 2, skin_texel(&look, TILE_SKIN_HEAD, 3, 8 + 2)), 1);
    CHECK_EQ_INT(fig_is(s_pic, 1, 4 + 3, 8 + 5, skin_texel(&look, TILE_SKIN_BODY, 8 + 3, 5)), 1);
    /* Beside the head: the page's own background. */
    CHECK_EQ_INT(fig_at(s_pic, 0, 0, 0)[0] == SETTINGS_BG_B && fig_at(s_pic, 0, 0, 0)[2] == SETTINGS_BG_R,
                 1);
    /* A new shirt: the figures and the shirt row's choice change, nothing else. */
    s.outfit_row = OUTFIT_SHIRT;
    settings_outfit_key(&s, KEYMAP_BIT_DRIGHT);
    s.outfit_row = 0; /* the chosen row's band stays where it was */
    settings_draw_bgr8(s_pic2, BW, BH, &s);
    right = SETTINGS_OUTFIT_FIG_X + SETTINGS_OUTFIT_FIG_STEP + 16 * SETTINGS_OUTFIT_SCALE;
    for (y = 0; y < BH; y++)
        for (x = 0; x < BW; x++) {
            int d = memcmp(px(s_pic, x, y), px(s_pic2, x, y), 3) != 0;
            int in_fig = x >= SETTINGS_OUTFIT_FIG_X && x < right && y >= SETTINGS_OUTFIT_FIG_Y &&
                         y < SETTINGS_OUTFIT_FIG_Y + 32 * SETTINGS_OUTFIT_SCALE;
            int in_row = y >= SETTINGS_OUTFIT_Y0 + OUTFIT_SHIRT * SETTINGS_OUTFIT_H &&
                         y < SETTINGS_OUTFIT_Y0 + (OUTFIT_SHIRT + 1) * SETTINGS_OUTFIT_H &&
                         x >= SETTINGS_OUTFIT_LESS_X + SETTINGS_OUTFIT_ARROW_W &&
                         x < SETTINGS_OUTFIT_MORE_X;

            figure += d && in_fig;
            moved += d && in_row;
            outside += d && !in_fig && !in_row;
        }
    CHECK_EQ_INT(figure > 0 && moved > 0, 1);
    CHECK_EQ_INT(outside, 0);
    outfit_look(s.outfit, &look);
    CHECK_EQ_INT(fig_is(s_pic2, 0, 4 + 3, 8 + 5, skin_texel(&look, TILE_SKIN_BODY, 3, 5)), 1);
    /* The figures fit on the screen; the rows' choices stop before them. */
    CHECK_EQ_INT(right <= BW, 1);
    CHECK_EQ_INT(SETTINGS_OUTFIT_MORE_X + SETTINGS_OUTFIT_ARROW_W <= SETTINGS_OUTFIT_FIG_X, 1);
    CHECK_EQ_INT(SETTINGS_OUTFIT_FIG_STEP >= 16 * SETTINGS_OUTFIT_SCALE, 1);
    /* The list shows CHARACTER on its last row: some name pixels lit there. */
    settings_toggle(&s);
    settings_toggle(&s);
    settings_draw_bgr8(s_pic, BW, BH, &s);
    {
        int y0 = SETTINGS_ROW_Y0 + SETTINGS_OUTFIT * SETTINGS_ROW_H, lit = 0;

        for (y = y0; y < y0 + SETTINGS_ROW_H; y++)
            for (x = SETTINGS_LABEL_X; x < SETTINGS_LABEL_X + font_text_width("CHARACTER", 2); x++)
                lit += px(s_pic, x, y)[0] == 200;
        CHECK_EQ_INT(lit > 20, 1);
    }
}

void test_outfit_page(void)
{
    test_open();
    test_keys();
    test_touch();
    test_paint();
    test_draw();
}
