#include <stdint.h>
#include <string.h>

#include "bag.h"
#include "block.h"
#include "blocktex.h"
#include "font.h"
#include "framebuffer.h"
#include "hotbar.h"
#include "invsort.h"
#include "saveui.h"
#include "settings.h"
#include "test.h"

/* Row 5-02: the bag, 27 more slots behind the BAG tab; two taps swap any
 * two slots, the bag's or the hotbar's. */

#define BW 320
#define BH 240
#define P HOTBAR_PITCH
#define HOT(k) (BAG_SLOTS + (k)) /* hotbar slot k, as bag_touch() holds it */

static unsigned char s_pic[BW * BH * 3];
static unsigned char s_ref[BW * BH * 3];
static uint32_t s_atlas[BLOCKTEX_TEXELS];

/* The middle of bag slot s, and of hotbar slot k. */
static int bx(int s) { return BAG_X0 + (s % BAG_COLS) * P + P / 2; }
static int by(int s) { return BAG_Y0 + (s / BAG_COLS) * P + P / 2; }
static int hx(int k) { return HOTBAR_X0 + k * P + P / 2; }
static int hy(void) { return HOTBAR_Y0 + P / 2; }

static void test_layout(void)
{
    int s;

    CHECK_EQ_INT(BAG_ROWS, 3);
    CHECK_EQ_INT(BAG_Y0, 90);
    CHECK_EQ_INT(BAG_TAB_X, 172); /* row 7-04: MAP made room */
    /* The panel sits between the tab and the hotbar's chosen frame. */
    CHECK_EQ_INT(BAG_Y0 - BAG_PAD > BAG_TAB_Y + BAG_TAB_H, 1);
    CHECK_EQ_INT(BAG_Y0 + BAG_ROWS * P + BAG_PAD < HOTBAR_Y0 - 1, 1);
    CHECK_EQ_INT(BAG_X0 - BAG_PAD >= 0 && BAG_X0 + BAG_COLS * P + BAG_PAD <= BW, 1);
    /* The tab: left of SAVE, clear of it and of the frame counter's corner. */
    CHECK_EQ_INT(BAG_TAB_X + BAG_TAB_W < SAVEUI_X, 1);
    CHECK_EQ_INT(BAG_TAB_X > 100, 1);
    for (s = 0; s < BAG_SLOTS; s++) {
        int x0 = BAG_X0 + (s % BAG_COLS) * P, y0 = BAG_Y0 + (s / BAG_COLS) * P;

        CHECK_EQ_INT(bag_slot_at(x0, y0), s);
        CHECK_EQ_INT(bag_slot_at(x0 + P - 1, y0 + P - 1), s);
        CHECK_EQ_INT(bag_slot_at(bx(s), by(s)), s);
    }
    CHECK_EQ_INT(bag_slot_at(BAG_X0 - 1, BAG_Y0 + 5), -1);
    CHECK_EQ_INT(bag_slot_at(BAG_X0 + BAG_COLS * P, BAG_Y0 + 5), -1);
    CHECK_EQ_INT(bag_slot_at(BAG_X0 + 5, BAG_Y0 - 1), -1);
    CHECK_EQ_INT(bag_slot_at(BAG_X0 + 5, BAG_Y0 + BAG_ROWS * P), -1);
    CHECK_EQ_INT(bag_slot_at(hx(0), hy()), -1); /* the hotbar is not the bag */
    CHECK_EQ_INT(bag_tab_hit(BAG_TAB_X, BAG_TAB_Y), 1);
    CHECK_EQ_INT(bag_tab_hit(BAG_TAB_X + BAG_TAB_W - 1, BAG_TAB_Y + BAG_TAB_H - 1), 1);
    CHECK_EQ_INT(bag_tab_hit(BAG_TAB_X - 1, BAG_TAB_Y + 5), 0);
    CHECK_EQ_INT(bag_tab_hit(BAG_TAB_X + BAG_TAB_W, BAG_TAB_Y + 5), 0);
    CHECK_EQ_INT(bag_tab_hit(BAG_TAB_X + 5, BAG_TAB_Y - 1), 0);
    CHECK_EQ_INT(bag_tab_hit(BAG_TAB_X + 5, BAG_TAB_Y + BAG_TAB_H), 0);
    CHECK_EQ_INT(bag_tab_hit(SAVEUI_X + 5, SAVEUI_Y + 5), 0);
}

static void test_touch(void)
{
    Bag b;
    Hotbar hb;
    int s, empty = 1;

    bag_init(&b);
    hotbar_init(&hb);
    for (s = 0; s < BAG_SLOTS; s++)
        empty &= b.block[s] == BLOCK_AIR;
    CHECK_EQ_INT(empty, 1);
    CHECK_EQ_INT(b.open == false && b.held == BAG_NONE, 1);
    /* Shut: the bag's place and the hotbar are not the bag's; the tab is. */
    hb.chosen = 2;
    CHECK_EQ_INT(bag_touch(&b, &hb, bx(4), by(4)), 0);
    CHECK_EQ_INT(bag_touch(&b, &hb, hx(0), hy()), 0);
    CHECK_EQ_INT(b.open == false && b.held == BAG_NONE, 1);
    CHECK_EQ_INT(bag_touch(&b, &hb, BAG_TAB_X + 3, BAG_TAB_Y + 3), 1);
    CHECK_EQ_INT(b.open, 1);
    /* Hotbar slot 0 (grass) held, then bag slot 5: they swap; the chosen
     * hotbar slot stays as it was. */
    CHECK_EQ_INT(bag_touch(&b, &hb, hx(0), hy()), 1);
    CHECK_EQ_INT(b.held, HOT(0));
    CHECK_EQ_INT(hb.chosen, 2);
    CHECK_EQ_INT(hb.block[0], BLOCK_GRASS);
    CHECK_EQ_INT(bag_touch(&b, &hb, bx(5), by(5)), 1);
    CHECK_EQ_INT(b.block[5] == BLOCK_GRASS && hb.block[0] == BLOCK_AIR && b.held == BAG_NONE, 1);
    CHECK_EQ_INT(hb.chosen, 2);
    /* Bag to bag. */
    CHECK_EQ_INT(bag_touch(&b, &hb, bx(5), by(5)), 1);
    CHECK_EQ_INT(b.held, 5);
    CHECK_EQ_INT(bag_touch(&b, &hb, bx(26), by(26)), 1);
    CHECK_EQ_INT(b.block[26] == BLOCK_GRASS && b.block[5] == BLOCK_AIR && b.held == BAG_NONE, 1);
    /* The held slot tapped again: let go, nothing moved. */
    CHECK_EQ_INT(bag_touch(&b, &hb, bx(26), by(26)), 1);
    CHECK_EQ_INT(bag_touch(&b, &hb, bx(26), by(26)), 1);
    CHECK_EQ_INT(b.held == BAG_NONE && b.block[26] == BLOCK_GRASS, 1);
    /* Somewhere that is no slot: let go, still the bag's tap. */
    CHECK_EQ_INT(bag_touch(&b, &hb, bx(26), by(26)), 1);
    CHECK_EQ_INT(bag_touch(&b, &hb, 160, 60), 1);
    CHECK_EQ_INT(b.held == BAG_NONE && b.block[26] == BLOCK_GRASS && b.open, 1);
    /* Hotbar to hotbar: dirt and stone change places, and the chosen
     * slot's block with them. */
    CHECK_EQ_INT(bag_touch(&b, &hb, hx(1), hy()), 1);
    CHECK_EQ_INT(bag_touch(&b, &hb, hx(2), hy()), 1);
    CHECK_EQ_INT(hb.block[1] == BLOCK_STONE && hb.block[2] == BLOCK_DIRT, 1);
    CHECK_EQ_INT(hotbar_block(&hb), BLOCK_DIRT);
    /* Bag to hotbar, the other way round: grass back into slot 0. */
    CHECK_EQ_INT(bag_touch(&b, &hb, bx(26), by(26)), 1);
    CHECK_EQ_INT(b.held, 26);
    CHECK_EQ_INT(bag_touch(&b, &hb, hx(0), hy()), 1);
    CHECK_EQ_INT(hb.block[0] == BLOCK_GRASS && b.block[26] == BLOCK_AIR, 1);
    /* An empty slot held, then a full one: the block moves into it. */
    CHECK_EQ_INT(bag_touch(&b, &hb, bx(13), by(13)), 1);
    CHECK_EQ_INT(bag_touch(&b, &hb, hx(3), hy()), 1);
    CHECK_EQ_INT(b.block[13] == BLOCK_TORCH && hb.block[3] == BLOCK_AIR, 1);
    /* Held, then the tab: shut, let go, nothing moved. */
    CHECK_EQ_INT(bag_touch(&b, &hb, bx(13), by(13)), 1);
    CHECK_EQ_INT(bag_touch(&b, &hb, BAG_TAB_X + BAG_TAB_W - 2, BAG_TAB_Y + BAG_TAB_H - 2), 1);
    CHECK_EQ_INT(b.open == false && b.held == BAG_NONE && b.block[13] == BLOCK_TORCH, 1);
    /* Shut again: a hotbar tap is the hotbar's. */
    CHECK_EQ_INT(bag_touch(&b, &hb, hx(4), hy()), 0);
    CHECK_EQ_INT(hb.chosen, 2);
}

/* Row 5-02: a saved bag comes back as it was, shut, water taken out. */
static void test_load(void)
{
    uint16_t blocks[BAG_SLOTS];
    Bag b;
    int s, kept = 0;

    for (s = 0; s < BAG_SLOTS; s++)
        blocks[s] = (uint8_t)(s % BLOCK_COUNT);
    blocks[3] = BLOCK_WATER;
    blocks[4] = BLOCK_FLOW_3;
    blocks[5] = BLOCK_FALL;
    b.open = true;
    b.held = 7;
    bag_load(&b, blocks);
    for (s = 0; s < BAG_SLOTS; s++)
        kept += b.block[s] == (block_is_water(blocks[s]) ? BLOCK_AIR : blocks[s]);
    CHECK_EQ_INT(kept, BAG_SLOTS);
    CHECK_EQ_INT(b.block[3] == BLOCK_AIR && b.block[4] == BLOCK_AIR && b.block[5] == BLOCK_AIR, 1);
    CHECK_EQ_INT(b.block[6], 6 % BLOCK_COUNT == BLOCK_WATER ? BLOCK_AIR : 6);
    CHECK_EQ_INT(b.block[1], BLOCK_GRASS);
    CHECK_EQ_INT(b.open == false && b.held == BAG_NONE, 1);
}

static void rect(unsigned char *buf, int x0, int y0, int w, int h, int r, int g, int b)
{
    int x, y;

    for (y = y0; y < y0 + h; y++)
        for (x = x0; x < x0 + w; x++)
            fb_put_bgr8(buf, BW, BH, x, y, (unsigned char)r, (unsigned char)g, (unsigned char)b);
}

/* The 2-pixel gold frame round the slot at (x0, y0), worked out pixel by
 * pixel: the square P + 2 across from (x0 - 1, y0 - 1), its outer 2 rows
 * and columns. */
static void gold_frame(unsigned char *buf, int x0, int y0)
{
    int x, y;

    for (y = y0 - 1; y <= y0 + P; y++)
        for (x = x0 - 1; x <= x0 + P; x++)
            if (x <= x0 || x >= x0 + P - 1 || y <= y0 || y >= y0 + P - 1)
                fb_put_bgr8(buf, BW, BH, x, y, SETTINGS_GOLD_R, SETTINGS_GOLD_G, SETTINGS_GOLD_B);
}

/* The picture the bag should leave over the green fill (and the hotbar,
 * when with_hotbar): the slots as hotbar_slot_draw_bgr8() draws them, which
 * test_hotbar.c checks pixel by pixel. */
static void expect(const Bag *b, const Hotbar *hb, int with_hotbar)
{
    int s;

    fb_fill_bgr8(s_ref, BW * BH, 80, 150, 60);
    if (with_hotbar)
        hotbar_draw_bgr8(s_ref, BW, BH, hb, s_atlas);
    if (b->open)
        rect(s_ref, BAG_TAB_X, BAG_TAB_Y, BAG_TAB_W, BAG_TAB_H, BAG_OPEN_R, BAG_OPEN_G, BAG_OPEN_B);
    else
        rect(s_ref, BAG_TAB_X, BAG_TAB_Y, BAG_TAB_W, BAG_TAB_H, SAVEUI_R, SAVEUI_G, SAVEUI_B);
    font_draw_bgr8(s_ref, BW, BH, BAG_TAB_X + (BAG_TAB_W - font_text_width("BAG", 2)) / 2,
                   BAG_TAB_Y + (BAG_TAB_H - FONT_H * 2) / 2, "BAG", 2, 255, 255, 255);
    if (!b->open)
        return;
    rect(s_ref, BAG_X0 - BAG_PAD, BAG_Y0 - BAG_PAD, BAG_COLS * P + 2 * BAG_PAD,
         BAG_ROWS * P + 2 * BAG_PAD, SETTINGS_BG_R, SETTINGS_BG_G, SETTINGS_BG_B);
    for (s = 0; s < BAG_SLOTS; s++)
        hotbar_slot_draw_bgr8(s_ref, BW, BH, BAG_X0 + (s % BAG_COLS) * P, BAG_Y0 + (s / BAG_COLS) * P,
                              b->block[s], s_atlas);
    { /* UI-4: SORT under SAVE, MOVE while a slot is held */
        const char *word = b->held >= 0 ? "MOVE" : "SORT";

        rect(s_ref, INVSORT_BAG_X, INVSORT_BAG_Y, INVSORT_BAG_W, INVSORT_BAG_H, SAVEUI_R, SAVEUI_G, SAVEUI_B);
        font_draw_bgr8(s_ref, BW, BH, INVSORT_BAG_X + (INVSORT_BAG_W - font_text_width(word, 2)) / 2,
                       INVSORT_BAG_Y + (INVSORT_BAG_H - FONT_H * 2) / 2, word, 2, 255, 255, 255);
    }
    if (b->held >= BAG_SLOTS)
        gold_frame(s_ref, HOTBAR_X0 + (b->held - BAG_SLOTS) * P, HOTBAR_Y0);
    else if (b->held >= 0)
        gold_frame(s_ref, BAG_X0 + (b->held % BAG_COLS) * P, BAG_Y0 + (b->held / BAG_COLS) * P);
}

/* Pixels of s_pic unlike s_ref. */
static int unlike(void)
{
    int i, n = 0;

    for (i = 0; i < BW * BH; i++)
        n += memcmp(s_pic + 3 * i, s_ref + 3 * i, 3) != 0;
    return n;
}

static int is_rgb(int x, int y, int r, int g, int b)
{
    const unsigned char *p = &s_pic[(x * BH + (BH - 1 - y)) * 3];

    return p[0] == b && p[1] == g && p[2] == r;
}

static void draw(const Bag *b, const Hotbar *hb, int with_hotbar)
{
    fb_fill_bgr8(s_pic, BW * BH, 80, 150, 60);
    if (with_hotbar)
        hotbar_draw_bgr8(s_pic, BW, BH, hb, s_atlas);
    bag_draw_bgr8(s_pic, BW, BH, b, s_atlas);
    expect(b, hb, with_hotbar);
}

static void test_draw(void)
{
    Bag b;
    Hotbar hb;
    int s, lit = 0, x, y;

    blocktex_build(s_atlas);
    hotbar_init(&hb);
    bag_init(&b);
    /* Shut: the tab alone, grey, "BAG" white in its middle. */
    draw(&b, &hb, 0);
    CHECK_EQ_INT(unlike(), 0);
    CHECK_EQ_INT(is_rgb(BAG_TAB_X, BAG_TAB_Y, SAVEUI_R, SAVEUI_G, SAVEUI_B), 1);
    CHECK_EQ_INT(is_rgb(BAG_TAB_X - 1, BAG_TAB_Y, 80, 150, 60), 1);
    CHECK_EQ_INT(is_rgb(bx(4), by(4), 80, 150, 60), 1); /* no panel */
    for (y = BAG_TAB_Y; y < BAG_TAB_Y + BAG_TAB_H; y++)
        for (x = BAG_TAB_X; x < BAG_TAB_X + BAG_TAB_W; x++)
            lit += is_rgb(x, y, 255, 255, 255);
    CHECK_EQ_INT(lit > 40, 1);
    /* Open: lighter tab, the dark panel, every slot drawn; a few blocks in. */
    for (s = 0; s < BAG_SLOTS; s++)
        b.block[s] = s % 4 == 0 ? BLOCK_STONE : s % 4 == 1 ? BLOCK_AIR : s % 4 == 2 ? BLOCK_LOG
                                                                                   : BLOCK_SAND;
    b.open = true;
    draw(&b, &hb, 0);
    CHECK_EQ_INT(unlike(), 0);
    CHECK_EQ_INT(is_rgb(BAG_TAB_X, BAG_TAB_Y, BAG_OPEN_R, BAG_OPEN_G, BAG_OPEN_B), 1);
    CHECK_EQ_INT(is_rgb(BAG_X0 - BAG_PAD, BAG_Y0 - BAG_PAD, SETTINGS_BG_R, SETTINGS_BG_G,
                        SETTINGS_BG_B), 1);
    CHECK_EQ_INT(is_rgb(BAG_X0 - BAG_PAD - 1, BAG_Y0, 80, 150, 60), 1);
    CHECK_EQ_INT(is_rgb(BAG_X0, BAG_Y0, 24, 24, 24), 1); /* slot 0's dark frame */
    CHECK_EQ_INT(is_rgb(bx(1), by(1), 60, 60, 60), 1);   /* slot 1 is empty */
    /* A bag slot held: the gold frame round it. */
    for (s = 0; s < BAG_SLOTS; s += 13) {
        b.held = s;
        draw(&b, &hb, 1);
        CHECK_EQ_INT(unlike(), 0);
        CHECK_EQ_INT(is_rgb(BAG_X0 + (s % BAG_COLS) * P - 1, BAG_Y0 + (s / BAG_COLS) * P - 1,
                            SETTINGS_GOLD_R, SETTINGS_GOLD_G, SETTINGS_GOLD_B), 1);
    }
    /* A hotbar slot held: the gold frame round that, over the hotbar. */
    for (s = 0; s < HOTBAR_SLOTS; s += 4) {
        b.held = HOT(s);
        draw(&b, &hb, 1);
        CHECK_EQ_INT(unlike(), 0);
        CHECK_EQ_INT(is_rgb(HOTBAR_X0 + s * P + 1, HOTBAR_Y0 + P, SETTINGS_GOLD_R, SETTINGS_GOLD_G,
                            SETTINGS_GOLD_B), 1);
    }
}

void test_bag(void)
{
    test_layout();
    test_touch();
    test_load();
    test_draw();
}
