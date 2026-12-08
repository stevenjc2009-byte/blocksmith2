#include <stdio.h>
#include <string.h>

#include "blocktex.h"
#include "build_tiles.h"
#include "itemmodel.h"
#include "png.h"
#include "save_io.h"
#include "test.h"
#include "test_backup_files.h"
#include "texpack.h"

/* Row 9-02: the block picture twice the size (blocktex.h): 256 across and
 * 512 down, a second page of 256 spare tiles under the first. Every tile's
 * texture coordinates sit in the picture, each on a tile of its own; the
 * last tile draws where its coordinates say; a texture pack made for the
 * 256 x 256 picture still lands in the same tiles; and the memory cost. */

#define ROOT "build-host/atlas2"
#define SPARE_EDGE 0xA0B4D0FFu /* blocktex.c's spare tile: border and diagonal */
#define OFF_SHEET 0xDEADBEEFu

static uint32_t s_atlas[BLOCKTEX_TEXELS], s_ref[BLOCKTEX_TEXELS], s_pic[BLOCKTEX_TEXELS];
static uint8_t s_png[540000];
static unsigned char s_seen[BLOCKTEX_TILES];

/* The texel of the picture that texture coordinates (u, v) hit. */
static uint32_t sample(const uint32_t *a, float u, float v)
{
    int x = (int)(u * BLOCKTEX_SIZE), y = (int)((1.0f - v) * BLOCKTEX_HEIGHT);

    if (x < 0 || y < 0 || x >= BLOCKTEX_SIZE || y >= BLOCKTEX_HEIGHT)
        return OFF_SHEET;
    return a[y * BLOCKTEX_SIZE + x];
}

static void check_sizes(void)
{
    CHECK_EQ_INT(BLOCKTEX_SIZE, 256);
    CHECK_EQ_INT(BLOCKTEX_HEIGHT, 512);
    CHECK_EQ_INT(BLOCKTEX_TILES, 512);
    CHECK_EQ_INT(TILE_SPARE_FIRST, 256);
    CHECK_EQ_INT(TILE_SPARE_END, 512);
    CHECK_EQ_INT(TILE_DYE_END <= TILE_SPARE_FIRST, 1); /* every old tile on page 1 */
    /* The GPU wants power-of-two sides, at most 1024. */
    CHECK_EQ_INT((BLOCKTEX_SIZE & (BLOCKTEX_SIZE - 1)) == 0 &&
                     (BLOCKTEX_HEIGHT & (BLOCKTEX_HEIGHT - 1)) == 0, 1);
    CHECK_EQ_INT(BLOCKTEX_SIZE <= 1024 && BLOCKTEX_HEIGHT <= 1024, 1);
    /* Memory: 4 bytes a texel; it was 262144. */
    CHECK_EQ_INT((int)(BLOCKTEX_TEXELS * sizeof(uint32_t)), 524288);
    CHECK_EQ_INT((int)sizeof s_atlas, 524288);
}

/* Every tile maps to its own in-sheet rectangle, in column i % 16, row i / 16. */
static void check_uvs(void)
{
    int t, bad_order = 0, bad_place = 0, dup = 0, off = 0;
    float uv[4];

    memset(s_seen, 0, sizeof s_seen);
    for (t = 0; t < BLOCKTEX_TILES; t++) {
        float left, top, dl, dt;
        int col, row;

        blocktex_tile_uv(t, uv);
        bad_order += !(uv[0] < uv[2] && uv[1] < uv[3]);
        off += uv[0] < 0.0f || uv[2] > 1.0f || uv[1] < 0.0f || uv[3] > 1.0f;
        left = (uv[0] - BLOCKTEX_INSET) * BLOCKTEX_SIZE;               /* texels from the left */
        top = (1.0f - uv[3] - BLOCKTEX_INSET_V) * BLOCKTEX_HEIGHT;    /* from the top */
        col = (int)(left + 0.5f) / BLOCKTEX_TILE;
        row = (int)(top + 0.5f) / BLOCKTEX_TILE;
        bad_place += col != t % BLOCKTEX_PER_ROW || row != t / BLOCKTEX_PER_ROW;
        dl = left - (float)(col * BLOCKTEX_TILE);
        dt = top - (float)(row * BLOCKTEX_TILE);
        bad_place += dl > 0.01f || dl < -0.01f || dt > 0.01f || dt < -0.01f;
        if (row < BLOCKTEX_ROWS && col < BLOCKTEX_PER_ROW)
            dup += s_seen[row * BLOCKTEX_PER_ROW + col]++;
        else
            bad_place++;
    }
    CHECK_EQ_INT(bad_order, 0);
    CHECK_EQ_INT(off, 0);
    CHECK_EQ_INT(bad_place, 0);
    CHECK_EQ_INT(dup, 0);
    /* Page 2 starts exactly half way down; the last tile is the bottom right. */
    blocktex_tile_uv(255, uv);
    CHECK_NEAR(uv[1], 0.5f + BLOCKTEX_INSET_V, 1e-5);
    blocktex_tile_uv(256, uv);
    CHECK_NEAR(uv[3], 0.5f - BLOCKTEX_INSET_V, 1e-5);
    blocktex_tile_uv(511, uv);
    CHECK_NEAR(uv[0], 15.0f / 16.0f + BLOCKTEX_INSET, 1e-5);
    CHECK_NEAR(uv[1], BLOCKTEX_INSET_V, 1e-5);
}

/* The built picture: page 2's tiles are the spare marker, page 1's are not,
 * and a sample at the last tile's own coordinates lands in it. */
static void check_draw(void)
{
    int t, wrong_spare = 0, spare_in_page1 = 0, x, y, sky2 = 0;
    uint32_t o;
    float uv[4];

    blocktex_build(s_atlas);
    for (t = 0; t < BLOCKTEX_TILES; t++) {
        int tx = (t % BLOCKTEX_PER_ROW) * BLOCKTEX_TILE, ty = (t / BLOCKTEX_PER_ROW) * BLOCKTEX_TILE;
        uint32_t c = s_atlas[ty * BLOCKTEX_SIZE + tx]; /* the border's first texel */

        if (t >= TILE_PET_FIRST && t < TILE_PET_END)
            continue; /* pets-: drawn in code */
        if (t >= TILE_VILL_FIRST && t < TILE_VILL_END)
            continue; /* vil-: the emerald and the villagers' tiles, drawn in code */
        if (t == TILE_COCOA_SMALL || t == TILE_COCOA_MID) /* cocoa-: drawn, no longer a slate square */
            continue;
        if (t >= TILE_MELON_FIRST && t < TILE_MELON_END)
            continue; /* mel-: the stems, seeds and slice, drawn in code */
        if (t >= TILE_MORE_FIRST && t < TILE_MORE_END)
            continue; /* the v0.4.0 blocks: drawn in code */
        if (t >= TILE_IM_FIRST && t < TILE_IM_END)
            continue; /* the v0.4.0 item picks: drawn in code */
        if (t == TILE_BLOB_SHADOW)
            continue; /* LIGHT-12: drawn in code */
        if (t >= TILE_ARMOR_FIRST && t < TILE_BOW_END)
            continue; /* PLAY-1, PLAY-2: drawn in code */
        if (t >= TILE_FIRE_FIRST && t < TILE_KIT_END)
            continue; /* PLAY-3, PLAY-7, ITM-1: drawn in code */
        if (t >= TILE_BREW_FIRST && t < TILE_BREW_END)
            continue; /* PLAY-8: drawn in code */
        if (t >= TILE_CIRC_FIRST && t < TILE_CIRC_END)
            continue; /* circ-: drawn in code */
        if (t >= TILE_RIFT && t <= TILE_EMBERGLOW) /* und-: drawn in code */
            continue;
        if (t >= TILE_BUILD_FIRST && t < TILE_BUILD_END) /* BUILD-5 and on: drawn in code */
            continue;
        if (t >= TILE_W1_FIRST && t < TILE_W1_END) /* WORLD-3 and on: drawn in code */
            continue;
        if (t >= TILE_DIM_FIRST && t < TILE_DIM_END) /* DIM-17: drawn in code */
            continue;
        if (t >= TILE_SWORDS_END) /* 9-08: the three swords took the first spare tiles */
            wrong_spare += c != SPARE_EDGE || s_atlas[(ty + 5) * BLOCKTEX_SIZE + tx + 9] == SPARE_EDGE;
        else
            spare_in_page1 += c == SPARE_EDGE;
    }
    CHECK_EQ_INT(wrong_spare, 0);
    CHECK_EQ_INT(spare_in_page1, 0);
    blocktex_tile_uv(511, uv);
    CHECK_EQ_INT(sample(s_atlas, uv[0], uv[3]), SPARE_EDGE); /* top left texel: border */
    CHECK_EQ_INT(sample(s_atlas, uv[2], uv[1]), SPARE_EDGE); /* bottom right: border */
    CHECK_EQ_INT(sample(s_atlas, (240 + 3.5f) / BLOCKTEX_SIZE, 1.0f - (496 + 9.5f) / BLOCKTEX_HEIGHT) != SPARE_EDGE, 1); /* inside: fill */
    CHECK_EQ_INT(s_atlas[BLOCKTEX_TEXELS - 1], SPARE_EDGE); /* the very last texel */
    /* The sun and the moons stay on page 1: no sky texel from page 2 on. */
    for (y = BLOCKTEX_SIZE; y < BLOCKTEX_HEIGHT; y++)
        for (x = 0; x < BLOCKTEX_SIZE; x++)
            sky2 += blocktex_sky_texel(x, y, &o);
    CHECK_EQ_INT(sky2, 0);
}

static void put_pack(const char *name, int h)
{
    char dir[SAVE_PATH_MAX], path[SAVE_PATH_MAX];
    size_t n;

    snprintf(dir, sizeof dir, ROOT "/packs/%s", name);
    CHECK_EQ_INT(save_make_dirs(dir), 1);
    CHECK_EQ_INT(save_join(path, dir, TEXPACK_FILE), 1);
    n = png_encode_rgba(s_pic, BLOCKTEX_SIZE, h, s_png, sizeof s_png);
    CHECK_EQ_INT(n > 0, 1);
    CHECK_EQ_INT(file_write(path, s_png, n), 1);
}

/* Tile t of a picture, its texel (x, y). */
static uint32_t *texel(uint32_t *a, int t, int x, int y)
{
    return a + ((t / BLOCKTEX_PER_ROW) * BLOCKTEX_TILE + y) * BLOCKTEX_SIZE +
           (t % BLOCKTEX_PER_ROW) * BLOCKTEX_TILE + x;
}

/* A pack painted for the 256 x 256 picture (tile i one colour of its own,
 * alpha FF) puts each colour into tile i and leaves page 2 as the game
 * made it; a 256 x 512 pack reaches page 2 too. */
static void check_packs(void)
{
    int t, x, y, wrong = 0, others = 0;

    blocktex_build(s_ref);
    wipe(ROOT);
    for (t = 0; t < BLOCKTEX_OLD_TILES; t++)
        for (y = 0; y < BLOCKTEX_TILE; y++)
            for (x = 0; x < BLOCKTEX_TILE; x++)
                *texel(s_pic, t, x, y) = ((uint32_t)t << 24) | ((uint32_t)(255 - t) << 16) | 0xFFu;
    put_pack("old", BLOCKTEX_SIZE); /* 256 x 256 */
    CHECK_EQ_INT(texpack_build(ROOT, "old", s_atlas), TEXPACK_LOADED);
    for (t = 0; t < BLOCKTEX_OLD_TILES; t++)
        for (y = 0; y < BLOCKTEX_TILE; y++)
            for (x = 0; x < BLOCKTEX_TILE; x++)
                wrong += *texel(s_atlas, t, x, y) != *texel(s_pic, t, x, y);
    CHECK_EQ_INT(wrong, 0); /* old tile i -> tile i */
    CHECK_EQ_INT(memcmp(s_atlas + BLOCKTEX_OLD_TILES * BLOCKTEX_TILE * BLOCKTEX_TILE,
                        s_ref + BLOCKTEX_OLD_TILES * BLOCKTEX_TILE * BLOCKTEX_TILE,
                        BLOCKTEX_SIZE * BLOCKTEX_SIZE * sizeof(uint32_t)), 0); /* page 2 as the game's */
    CHECK_EQ_INT(*texel(s_atlas, 5, 3, 3), (5u << 24) | (250u << 16) | 0xFFu);
    CHECK_EQ_INT(*texel(s_atlas, 200, 0, 0), (200u << 24) | (55u << 16) | 0xFFu);

    /* A 256 x 512 pack, tiles 300 and 511 only. */
    memset(s_pic, 0, sizeof s_pic);
    for (y = 0; y < BLOCKTEX_TILE; y++)
        for (x = 0; x < BLOCKTEX_TILE; x++) {
            *texel(s_pic, 300, x, y) = 0x11223344u;
            *texel(s_pic, 511, x, y) = 0x55667788u;
        }
    put_pack("new", BLOCKTEX_HEIGHT);
    CHECK_EQ_INT(texpack_build(ROOT, "new", s_atlas), TEXPACK_LOADED);
    CHECK_EQ_INT(*texel(s_atlas, 300, 7, 7), 0x11223344u);
    CHECK_EQ_INT(*texel(s_atlas, 511, 15, 0), 0x55667788u);
    for (t = 0; t < BLOCKTEX_TILES; t++)
        others += t != 300 && t != 511 && memcmp(texel(s_atlas, t, 0, 0), texel(s_ref, t, 0, 0), 64) != 0;
    CHECK_EQ_INT(others, 0);
    /* Any other height is refused. */
    put_pack("odd", 384);
    CHECK_EQ_INT(texpack_build(ROOT, "odd", s_atlas), TEXPACK_WRONG_SIZE);
    CHECK_EQ_INT(memcmp(s_atlas, s_ref, sizeof s_ref), 0);
    wipe(ROOT);
}

/* Held item models reach page-2 tiles (new item art goes there). */
static void check_itemmodel(void)
{
    int n = -1;

    blocktex_build(s_atlas);
    itemmodel_use_atlas(s_atlas);
    CHECK_EQ_INT(itemmodel_get(TILE_SPARE_FIRST, &n) != NULL && n > 0, 1);
    CHECK_EQ_INT(itemmodel_get(BLOCKTEX_TILES - 1, &n) != NULL && n > 0, 1);
    CHECK_EQ_INT(itemmodel_get(BLOCKTEX_TILES, &n) == NULL && n == 0, 1);
}

void test_atlas2(void)
{
    check_sizes();
    check_uvs();
    check_draw();
    check_packs();
    check_itemmodel();
}
