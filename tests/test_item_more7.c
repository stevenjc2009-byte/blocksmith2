#include <math.h>
#include <string.h>

#include "block.h"
#include "blocktex.h"
#include "item.h"
#include "item_more.h"
#include "item_zoom.h"
#include "mat4.h"
#include "test.h"
#include "test_item_more.h"
#include "view_cull.h"

/* The v0.4.0 item picks, ITM-14: the zoom lens (item_zoom.h). */

#define PI_F 3.14159265f

static Mat4 game_proj(void)
{
    Mat4 p;

    mat4_persp_tilt(&p, 60.0f * PI_F / 180.0f, 400.0f / 240.0f, 0.1f, 160.0f); /* game.c's */
    return p;
}

/* The lens as an item: one to a slot, listed, made of a glass block between two gold ingots. */
static void item(void)
{
    int g[9], n, x, y;
    const int ing = ITEM_GOLD_INGOT;

    CHECK_EQ_INT(ITEM_ZOOM_LENS > ITEM_DIAMOND_HOE && ITEM_ZOOM_LENS < ITEM_END, 1);
    CHECK_EQ_INT(item_more_is(ITEM_ZOOM_LENS), 1);
    CHECK_EQ_INT(item_tile(ITEM_ZOOM_LENS), TILE_ZOOM_LENS);
    CHECK_EQ_INT(item_count_max(ITEM_ZOOM_LENS), 1);
    CHECK_EQ_INT(im_listed(ITEM_ZOOM_LENS), 1);
    CHECK_EQ_INT(im_tile_solid(TILE_ZOOM_LENS) > 20, 1);
    for (x = 0; x < 3; x++) { /* a column of gold, glass, gold, in any of the three columns */
        im_grid(g, BLOCK_AIR, -1, 0);
        g[x] = ing;
        g[3 + x] = BLOCK_GLASS;
        g[6 + x] = ing;
        CHECK_EQ_INT(im_makes(g, &n), ITEM_ZOOM_LENS);
        CHECK_EQ_INT(n, 1);
    }
    im_grid(g, BLOCK_AIR, -1, 0); /* glass between iron ingots: no */
    g[0] = g[6] = ITEM_IRON_INGOT;
    g[3] = BLOCK_GLASS;
    CHECK_EQ_INT(im_makes(g, &n), BLOCK_AIR);
    im_grid(g, BLOCK_AIR, -1, 0); /* gold, gold, glass: no */
    g[0] = g[3] = ing;
    g[6] = BLOCK_GLASS;
    CHECK_EQ_INT(im_makes(g, &n), BLOCK_AIR);
    im_grid(g, BLOCK_AIR, -1, 0); /* a sideways row: no */
    g[0] = ing;
    g[1] = BLOCK_GLASS;
    g[2] = ing;
    CHECK_EQ_INT(im_makes(g, &n), BLOCK_AIR);
    /* The picture has the glass at the top right and the small end at the bottom left. */
    {
        int c[3], top = 0, bot = 0;

        for (y = 0; y < 8; y++)
            for (x = 8; x < 16; x++) {
                im_texel(TILE_ZOOM_LENS, x, y, c);
                top += (c[0] | c[1] | c[2]) != 0 && c[2] > c[0] + 40; /* the blue glass */
            }
        for (y = 8; y < 16; y++)
            for (x = 0; x < 8; x++) {
                im_texel(TILE_ZOOM_LENS, x, y, c);
                bot += c[2] > c[0] + 40;
            }
        CHECK_EQ_INT(top >= 3, 1);
        CHECK_EQ_INT(bot, 0);
    }
}

/* The projection: the same unless the lens is held, then narrower by ZOOM_FACTOR on both axes. */
static void projection(void)
{
    static const int NOT[5] = { BLOCK_AIR, ITEM_APPLE, ITEM_CLOCK, ITEM_DIAMOND_HOE, BLOCK_GLASS };
    Mat4 p = game_proj(), keep = game_proj(), scratch, marked;
    const Mat4 *z;
    int k, r, c;

    memset(&marked, 0x5A, sizeof marked);
    scratch = marked;
    for (k = 0; k < 5; k++) {
        CHECK_EQ_INT(zoom_held(NOT[k]), 0);
        CHECK_EQ_INT(zoom_proj(&scratch, &p, NOT[k]) == &p, 1); /* the very matrix, scratch untouched */
        CHECK_EQ_INT(memcmp(&scratch, &marked, sizeof marked), 0);
    }
    CHECK_EQ_INT(zoom_held(ITEM_ZOOM_LENS), 1);
    z = zoom_proj(&scratch, &p, ITEM_ZOOM_LENS);
    CHECK_EQ_INT(z == &scratch, 1);
    CHECK_EQ_INT(memcmp(&p, &keep, sizeof p), 0); /* the hand's projection is not touched */
    for (r = 0; r < 4; r++)
        for (c = 0; c < 4; c++) {
            if ((r == 0 && c == 1) || (r == 1 && c == 0))
                CHECK_NEAR(z->m[r][c], p.m[r][c] * ZOOM_FACTOR, 0.0001);
            else
                CHECK_NEAR(z->m[r][c], p.m[r][c], 0.0);
        }
    CHECK_EQ_INT(z->m[0][1] > 0.0f && z->m[1][0] < 0.0f, 1); /* the same way round */
    CHECK_NEAR(ZOOM_FACTOR, 3.0, 0.0);
    /* As the game's own projection with a field of view whose tan(half) is a third. */
    mat4_persp_tilt(&marked, 2.0f * atanf(tanf(30.0f * PI_F / 180.0f) / ZOOM_FACTOR), 400.0f / 240.0f, 0.1f, 160.0f);
    for (r = 0; r < 4; r++)
        for (c = 0; c < 4; c++)
            CHECK_NEAR(z->m[r][c], marked.m[r][c], 0.0002);
}

/* What is seen: 16 degrees off the axis is on screen, and through the lens
 * (a field of view of 21.5 degrees) is not; straight ahead stays; 5 degrees
 * off is seen in both. */
static void seen(void)
{
    Mat4 p = game_proj(), scratch;
    const Mat4 *z = zoom_proj(&scratch, &p, ITEM_ZOOM_LENS);
    const float ahead_lo[3] = { -0.5f, -0.5f, -11.0f }, ahead_hi[3] = { 0.5f, 0.5f, -10.0f };
    const float high_lo[3] = { -0.5f, 2.9f, -11.0f }, high_hi[3] = { 0.5f, 3.9f, -10.0f }; /* 16 to 21 degrees up */
    const float near_lo[3] = { -0.5f, 0.5f, -11.0f }, near_hi[3] = { 0.5f, 1.0f, -10.0f }; /* 3 to 6 degrees */
    const float side_lo[3] = { 5.0f, -0.5f, -11.0f }, side_hi[3] = { 6.0f, 0.5f, -10.0f }; /* 26 degrees right */

    CHECK_EQ_INT(view_cull_box_seen(&p, ahead_lo, ahead_hi), 1);
    CHECK_EQ_INT(view_cull_box_seen(z, ahead_lo, ahead_hi), 1);
    CHECK_EQ_INT(view_cull_box_seen(&p, near_lo, near_hi), 1);
    CHECK_EQ_INT(view_cull_box_seen(z, near_lo, near_hi), 1);
    CHECK_EQ_INT(view_cull_box_seen(&p, high_lo, high_hi), 1);
    CHECK_EQ_INT(view_cull_box_seen(z, high_lo, high_hi), 0);
    CHECK_EQ_INT(view_cull_box_seen(&p, side_lo, side_hi), 1);
    CHECK_EQ_INT(view_cull_box_seen(z, side_lo, side_hi), 0);
}

void test_item_more7(void)
{
    item();
    projection();
    seen();
}
