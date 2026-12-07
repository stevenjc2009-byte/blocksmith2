#include <stdint.h>
#include <string.h>

#include "bag.h"
#include "block.h"
#include "blocktex.h"
#include "hotbar.h"
#include "test.h"

/* Row 5-05: a slot holds a stack (hotbar.h): one taken when placed or
 * eaten, its count drawn in the slot's bottom right, and the bag's second
 * tap moving as many of the same kind as fit. */

#define BW 320
#define BH 240
#define P HOTBAR_PITCH

static unsigned char s_buf[BW * BH * 3];
static uint32_t s_atlas[BLOCKTEX_TEXELS];

static const unsigned char *px(int x, int y)
{
    return &s_buf[(x * BH + (BH - 1 - y)) * 3];
}

static int is_white(int x, int y)
{
    const unsigned char *p = px(x, y);

    return p[0] == 255 && p[1] == 255 && p[2] == 255;
}

/* White pixels in the rectangle w x h from (x0, y0). */
static int whites(int x0, int y0, int w, int h)
{
    int x, y, n = 0;

    for (y = y0; y < y0 + h; y++)
        for (x = x0; x < x0 + w; x++)
            n += is_white(x, y);
    return n;
}

/* Pixels no longer 77 grey, inside the slot at (x0, y0) and outside it. */
static void changed(int x0, int y0, int *in, int *out)
{
    int x, y;

    *in = *out = 0;
    for (y = 0; y < BH; y++)
        for (x = 0; x < BW; x++) {
            const unsigned char *p = px(x, y);
            int c = p[0] != 77 || p[1] != 77 || p[2] != 77;
            int inside = x >= x0 && x < x0 + P && y >= y0 && y < y0 + P;

            *in += c && inside;
            *out += c && !inside;
        }
}

static void test_take(void)
{
    Hotbar hb;

    hotbar_init(&hb);
    hb.chosen = 2; /* stone */
    hb.count[2] = 3;
    hotbar_take(&hb);
    CHECK_EQ_INT(hb.block[2] == BLOCK_STONE && hb.count[2] == 2, 1);
    hotbar_take(&hb);
    hotbar_take(&hb);
    CHECK_EQ_INT(hb.block[2] == BLOCK_AIR && hb.count[2] == 0, 1);
    hotbar_take(&hb); /* nothing left: nothing happens */
    CHECK_EQ_INT(hb.block[2] == BLOCK_AIR && hb.count[2] == 0, 1);
    CHECK_EQ_INT(hb.block[1] == BLOCK_DIRT && hb.count[1] == 1, 1); /* the others as they were */
    CHECK_EQ_INT(hb.block[3] == BLOCK_TORCH && hb.count[3] == 1, 1);
}

static void test_count_draw(void)
{
    const int x0 = HOTBAR_X0 + 3 * P, y0 = HOTBAR_Y0;
    int in, out, in7, n;

    /* One, none, or less: nothing drawn. */
    memset(s_buf, 77, sizeof s_buf);
    hotbar_count_draw_bgr8(s_buf, BW, BH, x0, y0, 1);
    hotbar_count_draw_bgr8(s_buf, BW, BH, x0, y0, 0);
    hotbar_count_draw_bgr8(s_buf, BW, BH, x0, y0, -4);
    changed(x0, y0, &in, &out);
    CHECK_EQ_INT(in + out, 0);
    /* Twelve: white digits with a dark shadow in the bottom right, all in
     * the slot, none in its top half or left third. */
    hotbar_count_draw_bgr8(s_buf, BW, BH, x0, y0, 12);
    changed(x0, y0, &in, &out);
    CHECK_EQ_INT(out, 0);
    n = whites(x0, y0, P, P);
    CHECK_EQ_INT(n > 10, 1);
    CHECK_EQ_INT(whites(x0, y0, P, P / 2) + whites(x0, y0, P / 3, P), 0);
    CHECK_EQ_INT(in > n, 1); /* the shadow */
    CHECK_EQ_INT(is_white(x0 + P - 2, y0 + P - 2), 0); /* clear of the frame */
    {
        int x, y, bare = 0; /* white digits must read on a white block (snow): dark on all four sides */

        for (y = y0 + 1; y < y0 + P - 1; y++)
            for (x = x0 + 1; x < x0 + P - 1; x++)
                if (is_white(x, y))
                    bare += (px(x - 1, y)[0] == 77) + (px(x + 1, y)[0] == 77) + (px(x, y - 1)[0] == 77) +
                            (px(x, y + 1)[0] == 77);
        CHECK_EQ_INT(bare, 0);
    }
    /* One digit is narrower than two. */
    memset(s_buf, 77, sizeof s_buf);
    hotbar_count_draw_bgr8(s_buf, BW, BH, x0, y0, 7);
    changed(x0, y0, &in7, &out);
    CHECK_EQ_INT(out == 0 && in7 > 0 && in7 < in, 1);
    /* A full stack fits too. */
    memset(s_buf, 77, sizeof s_buf);
    hotbar_count_draw_bgr8(s_buf, BW, BH, x0, y0, STACK_MAX);
    changed(x0, y0, &in, &out);
    CHECK_EQ_INT(out == 0 && in > 0, 1);
}

/* The hotbar and the open bag draw their counts. */
static void test_counts_shown(void)
{
    Hotbar hb;
    Bag bag;
    const int hx = HOTBAR_X0 + 4 * P, bx = BAG_X0 + 2 * P, by = BAG_Y0 + P;

    blocktex_build(s_atlas);
    hotbar_init(&hb);
    bag_init(&bag);
    memset(s_buf, 77, sizeof s_buf);
    hotbar_draw_bgr8(s_buf, BW, BH, &hb, s_atlas);
    CHECK_EQ_INT(whites(hx + P / 2, HOTBAR_Y0 + P / 2, P / 2 - 2, P / 2 - 2), 0); /* sand: one */
    hb.count[4] = 12;
    hotbar_draw_bgr8(s_buf, BW, BH, &hb, s_atlas);
    CHECK_EQ_INT(whites(hx + P / 2, HOTBAR_Y0 + P / 2, P / 2 - 2, P / 2 - 2) > 10, 1);
    bag.block[11] = BLOCK_LOG; /* row 1, column 2 */
    bag.count[11] = 40;
    bag.open = true;
    memset(s_buf, 77, sizeof s_buf);
    bag_draw_bgr8(s_buf, BW, BH, &bag, s_atlas);
    CHECK_EQ_INT(whites(bx + P / 2, by + P / 2, P / 2 - 2, P / 2 - 2) > 10, 1);
    bag.count[11] = 1;
    bag_draw_bgr8(s_buf, BW, BH, &bag, s_atlas);
    CHECK_EQ_INT(whites(bx + P / 2, by + P / 2, P / 2 - 2, P / 2 - 2), 0);
}

static int bx(int s) { return BAG_X0 + (s % BAG_COLS) * P + P / 2; }
static int by(int s) { return BAG_Y0 + (s / BAG_COLS) * P + P / 2; }

/* Hold bag slot s (or hotbar slot k as BAG_SLOTS + k), then tap slot t. */
static void move(Bag *b, Hotbar *hb, int s, int t)
{
    int x, y;

    x = s < BAG_SLOTS ? bx(s) : HOTBAR_X0 + (s - BAG_SLOTS) * P + P / 2;
    y = s < BAG_SLOTS ? by(s) : HOTBAR_Y0 + P / 2;
    CHECK_EQ_INT(bag_touch(b, hb, x, y), 1);
    x = t < BAG_SLOTS ? bx(t) : HOTBAR_X0 + (t - BAG_SLOTS) * P + P / 2;
    y = t < BAG_SLOTS ? by(t) : HOTBAR_Y0 + P / 2;
    CHECK_EQ_INT(bag_touch(b, hb, x, y), 1);
    CHECK_EQ_INT(b->held, BAG_NONE);
}

static void test_bag_stacks(void)
{
    Hotbar hb;
    Bag b;

    hotbar_init(&hb);
    bag_init(&b);
    b.open = true;
    b.block[0] = b.block[1] = b.block[2] = BLOCK_DIRT;
    b.count[0] = 40;
    b.count[1] = 30;
    b.count[2] = 5;
    /* The same kind: as many as fit, the rest left where it was. */
    move(&b, &hb, 0, 1);
    CHECK_EQ_INT(b.block[1] == BLOCK_DIRT && b.count[1] == STACK_MAX, 1);
    CHECK_EQ_INT(b.block[0] == BLOCK_DIRT && b.count[0] == 6, 1);
    /* Onto a full stack: nothing moves. */
    move(&b, &hb, 0, 1);
    CHECK_EQ_INT(b.count[0] == 6 && b.count[1] == STACK_MAX, 1);
    /* All of it fits: the held slot empties. */
    move(&b, &hb, 2, 0);
    CHECK_EQ_INT(b.block[0] == BLOCK_DIRT && b.count[0] == 11, 1);
    CHECK_EQ_INT(b.block[2] == BLOCK_AIR && b.count[2] == 0, 1);
    /* Another kind: the two stacks swap, counts and all. */
    move(&b, &hb, 0, BAG_SLOTS + 0);
    CHECK_EQ_INT(hb.block[0] == BLOCK_DIRT && hb.count[0] == 11, 1);
    CHECK_EQ_INT(b.block[0] == BLOCK_GRASS && b.count[0] == 1, 1);
    /* Onto an empty slot: moved whole. */
    move(&b, &hb, 1, 5);
    CHECK_EQ_INT(b.block[5] == BLOCK_DIRT && b.count[5] == STACK_MAX, 1);
    CHECK_EQ_INT(b.block[1] == BLOCK_AIR && b.count[1] == 0, 1);
    /* Hotbar dirt onto bag dirt. */
    move(&b, &hb, BAG_SLOTS + 0, 5);
    CHECK_EQ_INT(b.count[5] == STACK_MAX && hb.count[0] == 11, 1);
    move(&b, &hb, 5, BAG_SLOTS + 0);
    CHECK_EQ_INT(hb.count[0] == STACK_MAX && b.count[5] == 11, 1);
}

void test_stacks(void)
{
    test_take();
    test_count_draw();
    test_counts_shown();
    test_bag_stacks();
}
