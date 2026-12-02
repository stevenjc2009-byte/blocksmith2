#include <string.h>

#include "block.h"
#include "framebuffer.h"
#include "mapcolor.h"
#include "maptab.h"
#include "settings.h"
#include "test.h"

/* Row 7-04: the map's colours and shading, and its drawing: where a known
 * column lands, an unseen one near-black, and the player's arrow. */

#define BW 320
#define BH 240

static unsigned char s_pic[BW * BH * 3];
static MapTab s_m;
static Chunk s_c;

static void test_colours(void)
{
    int c[3], b, bad = 0;

    map_block_rgb(BLOCK_OAK_LEAVES, c);
    CHECK_EQ_INT(c[1] > c[0] + 40 && c[1] > c[2] + 40, 1); /* leaves: green */
    map_block_rgb(BLOCK_WATER, c);
    CHECK_EQ_INT(c[2] > c[0] + 100 && c[2] > c[1] + 60, 1); /* water: blue */
    map_block_rgb(BLOCK_SAND, c);
    CHECK_EQ_INT(c[0] > 200 && c[1] > 190 && c[2] > 120 && c[2] < c[0], 1); /* sand: pale */
    map_block_rgb(BLOCK_SNOW, c);
    CHECK_EQ_INT(c[0] > 235 && c[1] > 235 && c[2] > 235, 1); /* snow: white */
    map_block_rgb(BLOCK_GRASS, c);
    CHECK_EQ_INT(c[1] > c[0] && c[1] > c[2], 1);
    map_block_rgb(BLOCK_STONE, c);
    CHECK_EQ_INT(c[0] == c[1] && c[1] == c[2], 1);
    /* Every block has a colour inside 0..255, none near-black like unseen. */
    for (b = 1; b < BLOCK_COUNT; b++) {
        map_block_rgb(b, c);
        if (c[0] < 0 || c[0] > 255 || c[1] < 0 || c[1] > 255 || c[2] < 0 || c[2] > 255 ||
            c[0] + c[1] + c[2] < 60)
            bad++;
    }
    CHECK_EQ_INT(bad, 0);
}

static void test_shade(void)
{
    int c[3] = { 100, 150, 200 };

    map_shade(c, 0);
    CHECK_EQ_INT(c[0] == 100 && c[1] == 150 && c[2] == 200, 1);
    map_shade(c, 1); /* lighter */
    CHECK_EQ_INT(c[0] > 100 && c[1] > 150 && c[2] > 200, 1);
    c[0] = 100;
    c[1] = 150;
    c[2] = 200;
    map_shade(c, -1); /* darker */
    CHECK_EQ_INT(c[0] < 100 && c[1] < 150 && c[2] < 200, 1);
    c[0] = 250;
    c[1] = 255;
    c[2] = 10;
    map_shade(c, 1); /* never over 255 */
    CHECK_EQ_INT(c[0] <= 255 && c[1] <= 255 && c[2] <= 255, 1);
    CHECK_EQ_INT(map_relief(12, 10), 1); /* higher than the -Z neighbour: lighter */
    CHECK_EQ_INT(map_relief(10, 12), -1);
    CHECK_EQ_INT(map_relief(10, 10), 0);
}

static void px(int x, int y, int rgb[3])
{
    const unsigned char *q = s_pic + (x * BH + (BH - 1 - y)) * 3;

    rgb[0] = q[2];
    rgb[1] = q[1];
    rgb[2] = q[0];
}

static int px_is(int x, int y, int r, int g, int b)
{
    int got[3];

    px(x, y, got);
    return got[0] == r && got[1] == g && got[2] == b;
}

/* The screen position of the top-left pixel of world column (x, z) when
 * the player stands at the corner of column (0, 0) (maptab_follow(.., 0, 0)):
 * that column's top-left pixel is the arrow's middle. */
static int sx(int x) { return MAP_ARROW_X + x * MAP_PX; }
static int sy(int z) { return MAP_ARROW_Y + z * MAP_PX; }

static void test_draw(void)
{
    int stone[3], sand[3], dark[3], c[3], i;

    maptab_init(&s_m);
    chunk_clear(&s_c);
    for (i = 0; i < CHUNK_SIZE * CHUNK_SIZE; i++)
        chunk_set(&s_c, i % CHUNK_SIZE, 10, i / CHUNK_SIZE, BLOCK_STONE);
    chunk_set(&s_c, 5, 12, 3, BLOCK_SAND); /* a higher sand column at world (5, 3) */
    mapstore_record_chunk(&s_m.store, &s_c, 0, 0);
    s_m.open = true;
    maptab_follow(&s_m, 0.0f, 0.0f, 0.0f);
    memset(s_pic, 7, sizeof s_pic);
    maptab_draw_bgr8(s_pic, BW, BH, &s_m);

    /* The dark panel is there at its corner. */
    CHECK_EQ_INT(px_is(MAP_PANEL_X, MAP_PANEL_Y, SETTINGS_BG_R, SETTINGS_BG_G, SETTINGS_BG_B), 1);
    /* -Z is up and +X right: stone at (10, 10), 2 by 2 pixels. */
    map_block_rgb(BLOCK_STONE, stone);
    CHECK_EQ_INT(px_is(sx(10), sy(10), stone[0], stone[1], stone[2]), 1);
    CHECK_EQ_INT(px_is(sx(10) + 1, sy(10) + 1, stone[0], stone[1], stone[2]), 1);
    CHECK_EQ_INT(px_is(sx(10) + 2, sy(10), stone[0], stone[1], stone[2]), 1); /* the next one */
    /* The higher sand (5, 3) is lighter; the stone just south of it (5, 4) darker. */
    map_block_rgb(BLOCK_SAND, sand);
    map_shade(sand, 1);
    CHECK_EQ_INT(px_is(sx(5), sy(3), sand[0], sand[1], sand[2]), 1);
    CHECK_EQ_INT(px_is(sx(5) + 1, sy(3) + 1, sand[0], sand[1], sand[2]), 1);
    dark[0] = stone[0];
    dark[1] = stone[1];
    dark[2] = stone[2];
    map_shade(dark, -1);
    CHECK_EQ_INT(px_is(sx(5), sy(4), dark[0], dark[1], dark[2]), 1);
    /* Never seen (west of the chunk, north of it, far east): near-black. */
    CHECK_EQ_INT(px_is(sx(-1), sy(5), MAP_UNSEEN_R, MAP_UNSEEN_G, MAP_UNSEEN_B), 1);
    CHECK_EQ_INT(px_is(sx(5), sy(-2), MAP_UNSEEN_R, MAP_UNSEEN_G, MAP_UNSEEN_B), 1);
    CHECK_EQ_INT(px_is(sx(40), sy(5), MAP_UNSEEN_R, MAP_UNSEEN_G, MAP_UNSEEN_B), 1);
    /* The same through the single-column helper. */
    maptab_column_rgb(&s_m.store, 5, 3, c);
    CHECK_EQ_INT(c[0] == sand[0] && c[1] == sand[1] && c[2] == sand[2], 1);
    maptab_column_rgb(&s_m.store, -1, 5, c);
    CHECK_EQ_INT(c[0] == MAP_UNSEEN_R && c[1] == MAP_UNSEEN_G && c[2] == MAP_UNSEEN_B, 1);
    /* Following the player: a step east moves the same column 2 pixels west. */
    maptab_follow(&s_m, 1.0f, 0.0f, 0.0f);
    maptab_draw_bgr8(s_pic, BW, BH, &s_m);
    CHECK_EQ_INT(px_is(sx(5) - MAP_PX, sy(3), sand[0], sand[1], sand[2]), 1);
    /* Shut: the map is not drawn. */
    s_m.open = false;
    memset(s_pic, 7, sizeof s_pic);
    maptab_draw_bgr8(s_pic, BW, BH, &s_m);
    CHECK_EQ_INT(px_is(sx(10), sy(10), 7, 7, 7), 1);
}

static int white_at(int u, int v)
{
    return px_is(MAP_ARROW_X + u, MAP_ARROW_Y + v, 255, 255, 255);
}

/* map-fps (12-02): the drawing is kept between frames, but a change to what is
 * stored still shows, and a block change that leaves the tops alone keeps it. */
static void test_kept(void)
{
    int stone[3], sand[3];
    unsigned stamp;
    int i;

    maptab_init(&s_m);
    chunk_clear(&s_c);
    for (i = 0; i < CHUNK_SIZE * CHUNK_SIZE; i++)
        chunk_set(&s_c, i % CHUNK_SIZE, 10, i / CHUNK_SIZE, BLOCK_STONE);
    mapstore_record_chunk(&s_m.store, &s_c, 0, 0);
    s_m.open = true;
    maptab_follow(&s_m, 0.0f, 0.0f, 0.0f);
    maptab_draw_bgr8(s_pic, BW, BH, &s_m);
    map_block_rgb(BLOCK_STONE, stone);
    CHECK_EQ_INT(px_is(sx(10), sy(10), stone[0], stone[1], stone[2]), 1);
    CHECK_EQ_INT(px_is(sx(20), sy(10), MAP_UNSEEN_R, MAP_UNSEEN_G, MAP_UNSEEN_B), 1); /* chunk (1, 0) */
    /* Under the top, and the top set again as it was: the same stamp, the drawing kept. */
    stamp = s_m.store.stamp;
    chunk_set(&s_c, 10, 5, 10, BLOCK_SAND);
    mapstore_set_column(&s_m.store, &s_c, 0, 0, 10, 5, 10);
    mapstore_set_column(&s_m.store, &s_c, 0, 0, 10, 10, 10);
    CHECK_EQ_INT(s_m.store.stamp == stamp, 1);
    /* A new top: drawn, though the player has not moved. */
    chunk_set(&s_c, 10, 11, 10, BLOCK_SAND);
    mapstore_set_column(&s_m.store, &s_c, 0, 0, 10, 11, 10);
    CHECK_EQ_INT(s_m.store.stamp != stamp, 1);
    memset(s_pic, 7, sizeof s_pic);
    maptab_draw_bgr8(s_pic, BW, BH, &s_m);
    map_block_rgb(BLOCK_SAND, sand);
    map_shade(sand, map_relief(11, 10));
    CHECK_EQ_INT(px_is(sx(10), sy(10), sand[0], sand[1], sand[2]), 1);
    CHECK_EQ_INT(px_is(sx(11), sy(10), stone[0], stone[1], stone[2]), 1); /* the rest still drawn */
    /* A chunk seen for the first time shows too. */
    mapstore_record_chunk(&s_m.store, &s_c, 1, 0);
    maptab_draw_bgr8(s_pic, BW, BH, &s_m);
    CHECK_EQ_INT(px_is(sx(20), sy(10), stone[0], stone[1], stone[2]), 1);
    /* A store made anew (a world loaded): nothing seen. */
    maptab_init(&s_m);
    s_m.open = true;
    maptab_follow(&s_m, 0.0f, 0.0f, 0.0f);
    maptab_draw_bgr8(s_pic, BW, BH, &s_m);
    CHECK_EQ_INT(px_is(sx(10), sy(10), MAP_UNSEEN_R, MAP_UNSEEN_G, MAP_UNSEEN_B), 1);
}

static void test_arrow(void)
{
    int u, v, n = 0;

    maptab_init(&s_m);
    s_m.open = true;
    /* North: the tip is up, the base is wide at the bottom. */
    maptab_follow(&s_m, 0.0f, 0.0f, 0.0f);
    maptab_draw_bgr8(s_pic, BW, BH, &s_m);
    CHECK_EQ_INT(white_at(0, 0), 1); /* the middle */
    CHECK_EQ_INT(white_at(0, -2), 1);
    CHECK_EQ_INT(white_at(-2, -2), 0);
    CHECK_EQ_INT(white_at(2, -2), 0);
    CHECK_EQ_INT(white_at(-2, 2), 1);
    CHECK_EQ_INT(white_at(2, 2), 1);
    CHECK_EQ_INT(white_at(2, 0), 0);
    /* East (a quarter turn right): the tip points to +X. */
    maptab_follow(&s_m, 0.0f, 0.0f, 1.5707963f);
    maptab_draw_bgr8(s_pic, BW, BH, &s_m);
    CHECK_EQ_INT(white_at(0, 0), 1);
    CHECK_EQ_INT(white_at(2, 0), 1);
    CHECK_EQ_INT(white_at(-2, -2), 1);
    CHECK_EQ_INT(white_at(-2, 2), 1);
    CHECK_EQ_INT(white_at(0, -2), 0);
    CHECK_EQ_INT(white_at(2, 2), 0);
    /* South: the tip is down. */
    maptab_follow(&s_m, 0.0f, 0.0f, 3.1415927f);
    maptab_draw_bgr8(s_pic, BW, BH, &s_m);
    CHECK_EQ_INT(white_at(0, 2), 1);
    CHECK_EQ_INT(white_at(2, 2), 0);
    CHECK_EQ_INT(white_at(2, -2), 1);
    /* West: the tip is left. */
    maptab_follow(&s_m, 0.0f, 0.0f, 4.712389f);
    maptab_draw_bgr8(s_pic, BW, BH, &s_m);
    CHECK_EQ_INT(white_at(-2, 0), 1);
    CHECK_EQ_INT(white_at(0, 2), 0);
    /* About 5 by 5: a handful of pixels, none outside it. */
    for (v = -2; v <= 2; v++)
        for (u = -2; u <= 2; u++)
            n += maptab_arrow_pixel(u, v, 0.0f);
    CHECK_EQ_INT(n >= 9 && n <= 17, 1);
    CHECK_EQ_INT(white_at(3, 0) || white_at(-3, 0) || white_at(0, 3) || white_at(0, -3), 0);
}

void test_mapcolor(void)
{
    test_colours();
    test_shade();
    test_draw();
    test_kept();
    test_arrow();
}
