#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "bag.h"
#include "block.h"
#include "blocktex.h"
#include "font.h"
#include "fps.h"
#include "framebuffer.h"
#include "hotbar.h"
#include "picker.h"
#include "saveui.h"
#include "settings.h"
#include "test.h"

/* Row 5-03: the creative block picker behind the BLOCKS tab; a tap puts a
 * block in the chosen hotbar slot. */

#define BW 320
#define BH 240
#define P HOTBAR_PITCH
#define MORE (BLOCK_VINE - BLOCK_POLISHED_STONE + 3 + 7 + 1) /* WORLD-3: the snow layer last; the v0.4.0 blocks, after every older one; PLAY-9: and the anvil; PLAY-8: the brewing stand; BUILD-5: then the two pistons; BUILD-6: hopper, dropper, note block; BUILD-4: banner, item frame */
#define WATERS 9 /* BLOCK_WATER, the seven flows and BLOCK_FALL */
#define TURNED 57 /* BUILD-5: the two pistons' heads; row 5-09: the chest and the furnace turned south, west and north (block_turned()); row 5-10 the ladder's other three, the door's other 15, the bed's other 7; row 6-06 the rail's other 9 shapes; row 7-10 the sign's other 3; dye- the cocoa pod's other 3; cocoa- and its 8 younger ones; circ- the lit lamp */

static unsigned char s_pic[BW * BH * 3];
static unsigned char s_ref[BW * BH * 3];
static uint32_t s_atlas[BLOCKTEX_TEXELS];

/* The middle of picker slot s, of hotbar slot k and of arrow button k
 * (0 back a page, 1 on a page). */
static int sx(int s) { return BAG_X0 + (s % BAG_COLS) * P + P / 2; }
static int sy(int s) { return BAG_Y0 + (s / BAG_COLS) * P + P / 2; }
static int hx(int k) { return HOTBAR_X0 + k * P + P / 2; }
static int hy(void) { return HOTBAR_Y0 + P / 2; }
static int px(int k) { return PICKER_PAGE_X0 + k * (PICKER_PAGE_W + PICKER_PAGE_GAP) + PICKER_PAGE_W / 2; }
static int py(void) { return PICKER_PAGE_Y + PICKER_PAGE_W / 2; }

/* shp-: where block b is in the list, -1 if not there, so these checks
 * hold whatever blocks are added after it. */
static int place_of(int b)
{
    int i;

    for (i = 0; i < picker_count(); i++)
        if (picker_block(i) == b)
            return i;
    return -1;
}

static void test_list(void)
{
    int seen[BLOCK_COUNT] = { 0 };
    int i, b, ok = 1, waters = 0, turned = 0, f = place_of(BLOCK_FURNACE);

    for (b = 0; b < BLOCK_COUNT; b++) {
        waters += block_is_water(b);
        turned += block_unturned(b) != b;
    }
    CHECK_EQ_INT(waters, WATERS);
    CHECK_EQ_INT(turned, TURNED);
    CHECK_EQ_INT(picker_count(), BLOCK_COUNT - 1 - WATERS - TURNED - 4 - 12 - 6 + picker_item_count()); /* PLAY-7: no carrot or potato stage; mel-: no stems; bkt-: and the three buckets; row 6-03: no wheat stage; fxi-: no flowing lava */
    CHECK_EQ_INT(picker_pages(), (picker_count() + PICKER_PER_PAGE - 1) / PICKER_PER_PAGE);
    CHECK_EQ_INT(picker_pages() >= 4, 1); /* blk-: 44 more blocks */
    CHECK_EQ_INT(picker_block(0), BLOCK_GRASS);
    CHECK_EQ_INT(picker_block(3), BLOCK_TORCH);
    CHECK_EQ_INT(picker_block(f), BLOCK_FURNACE); /* its turned ids after it */
    CHECK_EQ_INT(picker_block(f + 1), BLOCK_GLASS);   /* row 5-10 */
    CHECK_EQ_INT(picker_block(f + 2), BLOCK_LADDER);  /* the one facing +x only */
    CHECK_EQ_INT(picker_block(f + 3), BLOCK_DOOR);    /* the shut lower half only */
    CHECK_EQ_INT(picker_block(f + 4), BLOCK_BED);     /* the foot facing +x only */
    CHECK_EQ_INT(picker_block(f + 5), BLOCK_FARMLAND); /* row 6-03 */
    CHECK_EQ_INT(picker_block(f + 6), BLOCK_RAIL);     /* row 6-06: the straight one along z only */
    CHECK_EQ_INT(picker_block(f + 7), BLOCK_SIGN);     /* row 7-10: the one facing +x only */
    CHECK_EQ_INT(f > 0, 1);
    CHECK_EQ_INT(picker_block(picker_count() - 18 - MORE - picker_item_count()), BLOCK_LANTERN); /* bkt-: the buckets after it; the last id held (fxi-: flowing lava after it; itm-: then cane and the cobweb; dye-: then lapis ore, the pod, the lily) */
    CHECK_EQ_INT(picker_block(picker_count() - 17 - MORE - picker_item_count()) == BLOCK_SUGAR_CANE &&
                 picker_block(picker_count() - 16 - MORE - picker_item_count()) == BLOCK_COBWEB, 1);
    CHECK_EQ_INT(picker_block(picker_count() - 15 - MORE - picker_item_count()) == BLOCK_LAPIS_ORE &&
                 picker_block(picker_count() - 14 - MORE - picker_item_count()) == BLOCK_COCOA &&
                 picker_block(picker_count() - 13 - MORE - picker_item_count()) == BLOCK_LILY_OF_THE_VALLEY, 1);
    /* circ-: then its 7, the lit lamp left out (an unlit one held) */
    CHECK_EQ_INT(picker_block(picker_count() - 12 - MORE - picker_item_count()) == BLOCK_RED_ORE &&
                 picker_block(picker_count() - 7 - MORE - picker_item_count()) == BLOCK_LAMP &&
                 picker_block(picker_count() - 6 - MORE - picker_item_count()) == BLOCK_REPEATER, 1);
    CHECK_EQ_INT(picker_block(picker_count() - 5 - MORE - picker_item_count()) == BLOCK_RIFT && /* und-: its four */
                 picker_block(picker_count() - 2 - MORE - picker_item_count()) == BLOCK_EMBERGLOW, 1);
    /* Every block of the later groups, in id order after the sign: shp-'s
     * 12, sto-'s 2, the cav- group's 5 and blk-'s 44, saplings too. */
    for (b = BLOCK_OAK_STAIRS; b <= BLOCK_LANTERN; b++)
        ok &= picker_block(f + 8 + b - BLOCK_OAK_STAIRS) == b;
    CHECK_EQ_INT(ok, 1);
    CHECK_EQ_INT(BLOCK_LANTERN - BLOCK_OAK_STAIRS + 1, 12 + 2 + 5 + 44);
    CHECK_EQ_INT(place_of(BLOCK_BIRCH_PLANKS) >= 0 && place_of(BLOCK_ACACIA_SAPLING) >= 0 &&
                     place_of(BLOCK_LAVA) >= 0 && place_of(BLOCK_BARREL) >= 0, 1);
    CHECK_EQ_INT(picker_block(-1), BLOCK_AIR);
    CHECK_EQ_INT(picker_block(picker_count()), BLOCK_AIR);
    CHECK_EQ_INT(picker_block(1000), BLOCK_AIR);
    /* Every block that can be held, once each, in block.h's order. */
    for (i = 0; i < picker_count() - picker_item_count(); i++) { /* bkt-: the buckets, test_bucket_flow.c */
        b = picker_block(i);
        ok &= b > BLOCK_AIR && b < BLOCK_COUNT && !block_is_water(b) && block_unturned(b) == b && !block_is_crop(b);
        ok &= i == 0 || b > picker_block(i - 1);
        if (b > BLOCK_AIR && b < BLOCK_COUNT)
            seen[b]++;
    }
    CHECK_EQ_INT(ok, 1);
    for (b = BLOCK_AIR + 1; b < BLOCK_COUNT; b++)
        CHECK_EQ_INT(seen[b], block_is_water(b) || block_unturned(b) != b || block_is_crop(b) ||
                                  (block_is_lava(b) && b != BLOCK_LAVA) ? 0 : 1); /* fxi- */
}

static void test_layout(void)
{
    int k, last = PICKER_PAGE_BUTTONS - 1;
    char label[24];

    /* The two arrow buttons: clear of the frame counter and of the tab,
     * however many pages (blk-, 11-30). */
    CHECK_EQ_INT(PICKER_PAGE_BUTTONS, 2);
    CHECK_EQ_INT(PICKER_PAGE_X0 > FPS_BOX_X + 2 * FPS_PAD + font_text_width("XXXXXX", FPS_SCALE), 1);
    CHECK_EQ_INT(PICKER_PAGE_X0 + last * (PICKER_PAGE_W + PICKER_PAGE_GAP) + PICKER_PAGE_W < BAG_TAB_X, 1);
    /* PAGE N OF M: between the tab row and the panel, on the screen, even
     * at three-digit pages. */
    picker_label(0, label);
    CHECK_EQ_INT(strncmp(label, "PAGE 1 OF ", 10), 0);
    CHECK_EQ_INT(atoi(label + 10), picker_pages());
    picker_label(picker_pages() - 1, label);
    CHECK_EQ_INT(atoi(label + 5), picker_pages());
    CHECK_EQ_INT(PICKER_LABEL_Y - PICKER_LABEL_PAD > BAG_TAB_Y + BAG_TAB_H, 1);
    CHECK_EQ_INT(PICKER_LABEL_Y + FONT_H * PICKER_LABEL_SCALE + PICKER_LABEL_PAD < BAG_Y0 - BAG_PAD, 1);
    CHECK_EQ_INT(BAG_X0 - BAG_PAD + font_text_width("PAGE 100 OF 100", PICKER_LABEL_SCALE) +
                     2 * PICKER_LABEL_PAD <= BW, 1);
    for (k = 0; k <= last; k++) {
        int x0 = PICKER_PAGE_X0 + k * (PICKER_PAGE_W + PICKER_PAGE_GAP);

        CHECK_EQ_INT(picker_page_at(x0, PICKER_PAGE_Y), k);
        CHECK_EQ_INT(picker_page_at(x0 + PICKER_PAGE_W - 1, PICKER_PAGE_Y + PICKER_PAGE_W - 1), k);
        CHECK_EQ_INT(picker_page_at(x0 + PICKER_PAGE_W, PICKER_PAGE_Y + 5), -1); /* the gap */
        CHECK_EQ_INT(picker_page_at(x0 + 5, PICKER_PAGE_Y - 1), -1);
        CHECK_EQ_INT(picker_page_at(x0 + 5, PICKER_PAGE_Y + PICKER_PAGE_W), -1);
    }
    CHECK_EQ_INT(picker_page_at(PICKER_PAGE_X0 - 1, py()), -1);
    CHECK_EQ_INT(picker_page_at(px(last + 1), py()), -1);
    CHECK_EQ_INT(picker_page_at(BAG_TAB_X + 5, BAG_TAB_Y + 5), -1);
}

static void test_touch(void)
{
    Picker pk;
    Hotbar hb, before;

    picker_init(&pk);
    hotbar_init(&hb);
    CHECK_EQ_INT(pk.open == false && pk.page == 0, 1);
    /* Shut: its place, the page buttons and the hotbar are not its own. */
    hb.chosen = 2;
    before = hb;
    CHECK_EQ_INT(picker_touch(&pk, &hb, sx(4), sy(4)), 0);
    CHECK_EQ_INT(picker_touch(&pk, &hb, px(1), py()), 0);
    CHECK_EQ_INT(picker_touch(&pk, &hb, hx(0), hy()), 0);
    CHECK_EQ_INT(memcmp(&hb, &before, sizeof hb) == 0 && pk.page == 0 && !pk.open, 1);
    CHECK_EQ_INT(picker_touch(&pk, &hb, BAG_TAB_X + 3, BAG_TAB_Y + 3), 1);
    CHECK_EQ_INT(pk.open, 1);
    /* A block goes into the chosen slot only; it stays open, the choice too. */
    CHECK_EQ_INT(picker_touch(&pk, &hb, sx(5), sy(5)), 1);
    CHECK_EQ_INT(hb.block[2], picker_block(5));
    CHECK_EQ_INT(hb.block[0] == before.block[0] && hb.block[1] == before.block[1], 1);
    CHECK_EQ_INT(hb.block[3] == before.block[3] && hb.block[8] == before.block[8], 1);
    CHECK_EQ_INT(hb.chosen == 2 && pk.open, 1);
    /* The hotbar still chooses (left to hotbar_tap()). */
    CHECK_EQ_INT(picker_touch(&pk, &hb, hx(6), hy()), 0);
    hb.chosen = 6;
    CHECK_EQ_INT(picker_touch(&pk, &hb, sx(26), sy(26)), 1);
    CHECK_EQ_INT(hb.block[6], picker_block(26));
    CHECK_EQ_INT(hb.block[2], picker_block(5));
    /* The same block may be in two slots: nothing is used up. */
    hb.chosen = 7;
    CHECK_EQ_INT(picker_touch(&pk, &hb, sx(5), sy(5)), 1);
    CHECK_EQ_INT(hb.block[7] == picker_block(5) && hb.block[2] == picker_block(5), 1);
    /* On a page: its first slot is block 27. */
    CHECK_EQ_INT(picker_touch(&pk, &hb, px(1), py()), 1);
    CHECK_EQ_INT(pk.page, 1);
    CHECK_EQ_INT(picker_touch(&pk, &hb, sx(0), sy(0)), 1);
    CHECK_EQ_INT(hb.block[7], picker_block(PICKER_PER_PAGE));
    /* On again, and back: one page each way. */
    CHECK_EQ_INT(picker_touch(&pk, &hb, px(1), py()) && pk.page == 2, 1);
    CHECK_EQ_INT(picker_touch(&pk, &hb, px(0), py()) && pk.page == 1, 1);
    CHECK_EQ_INT(picker_touch(&pk, &hb, px(0), py()) && pk.page == 0, 1);
    /* Back from the first: round to the last page; past its last block,
     * nothing (93 blocks: the last page holds 12). */
    CHECK_EQ_INT(picker_touch(&pk, &hb, px(0), py()), 1);
    CHECK_EQ_INT(pk.page, picker_pages() - 1);
    CHECK_EQ_INT(picker_touch(&pk, &hb, sx(0), sy(0)), 1);
    CHECK_EQ_INT(hb.block[7], picker_block((picker_pages() - 1) * PICKER_PER_PAGE));
    before = hb;
    { /* the first slot past the last item (the last page is not always full: it was 12 of 27) */
        int used = picker_count() - (picker_pages() - 1) * PICKER_PER_PAGE;

        if (used < PICKER_PER_PAGE) {
            CHECK_EQ_INT(picker_touch(&pk, &hb, sx(used), sy(used)), 1);
            CHECK_EQ_INT(memcmp(&hb, &before, sizeof hb), 0);
        }
    }
    /* Somewhere that is nothing: not its tap (the label strip too). */
    CHECK_EQ_INT(picker_touch(&pk, &hb, 160, 60), 0);
    CHECK_EQ_INT(picker_touch(&pk, &hb, 20, PICKER_LABEL_Y + 4), 0);
    /* On from the last: round to the first. */
    CHECK_EQ_INT(picker_touch(&pk, &hb, px(1), py()), 1);
    CHECK_EQ_INT(pk.page, 0);
    /* The tab shuts it; the page is kept for next time. */
    CHECK_EQ_INT(picker_touch(&pk, &hb, px(1), py()), 1);
    CHECK_EQ_INT(picker_touch(&pk, &hb, BAG_TAB_X + BAG_TAB_W - 2, BAG_TAB_Y + BAG_TAB_H - 2), 1);
    CHECK_EQ_INT(!pk.open && pk.page == 1, 1);
    before = hb;
    CHECK_EQ_INT(picker_touch(&pk, &hb, sx(0), sy(0)), 0);
    CHECK_EQ_INT(memcmp(&hb, &before, sizeof hb), 0);
}

static void rect(unsigned char *buf, int x0, int y0, int w, int h, int r, int g, int b)
{
    int x, y;

    for (y = y0; y < y0 + h; y++)
        for (x = x0; x < x0 + w; x++)
            fb_put_bgr8(buf, BW, BH, x, y, (unsigned char)r, (unsigned char)g, (unsigned char)b);
}

/* The 2-pixel gold frame round the slot at (x0, y0), pixel by pixel. */
static void gold_frame(unsigned char *buf, int x0, int y0)
{
    int x, y;

    for (y = y0 - 1; y <= y0 + P; y++)
        for (x = x0 - 1; x <= x0 + P; x++)
            if (x <= x0 || x >= x0 + P - 1 || y <= y0 || y >= y0 + P - 1)
                fb_put_bgr8(buf, BW, BH, x, y, SETTINGS_GOLD_R, SETTINGS_GOLD_G, SETTINGS_GOLD_B);
}

/* The picture the picker should leave over the green fill and the hotbar. */
static void expect(const Picker *pk, const Hotbar *hb)
{
    int s, k, b, x, y, i;
    char label[24];

    fb_fill_bgr8(s_ref, BW * BH, 80, 150, 60);
    hotbar_draw_bgr8(s_ref, BW, BH, hb, s_atlas);
    if (pk->open)
        rect(s_ref, BAG_TAB_X, BAG_TAB_Y, BAG_TAB_W, BAG_TAB_H, BAG_OPEN_R, BAG_OPEN_G, BAG_OPEN_B);
    else
        rect(s_ref, BAG_TAB_X, BAG_TAB_Y, BAG_TAB_W, BAG_TAB_H, SAVEUI_R, SAVEUI_G, SAVEUI_B);
    font_draw_bgr8(s_ref, BW, BH, BAG_TAB_X + (BAG_TAB_W - font_text_width("BLOCKS", 2)) / 2,
                   BAG_TAB_Y + (BAG_TAB_H - FONT_H * 2) / 2, "BLOCKS", 2, 255, 255, 255);
    if (!pk->open)
        return;
    rect(s_ref, BAG_X0 - BAG_PAD, BAG_Y0 - BAG_PAD, BAG_COLS * P + 2 * BAG_PAD,
         BAG_ROWS * P + 2 * BAG_PAD, SETTINGS_BG_R, SETTINGS_BG_G, SETTINGS_BG_B);
    for (s = 0; s < PICKER_PER_PAGE; s++)
        hotbar_slot_draw_bgr8(s_ref, BW, BH, BAG_X0 + (s % BAG_COLS) * P, BAG_Y0 + (s / BAG_COLS) * P,
                              picker_block(pk->page * PICKER_PER_PAGE + s), s_atlas);
    for (s = 0; s < PICKER_PER_PAGE; s++) {
        b = picker_block(pk->page * PICKER_PER_PAGE + s);
        if (b != BLOCK_AIR && b == hb->block[hb->chosen])
            gold_frame(s_ref, BAG_X0 + (s % BAG_COLS) * P, BAG_Y0 + (s / BAG_COLS) * P);
    }
    /* Grey buttons with white arrows: a pixel i columns back from the
     * point is white if it is within i + 1 rows of the middle line. */
    for (k = 0; k < PICKER_PAGE_BUTTONS; k++) {
        int x0 = PICKER_PAGE_X0 + k * (PICKER_PAGE_W + PICKER_PAGE_GAP);
        int mid = PICKER_PAGE_Y + PICKER_PAGE_W / 2; /* the row under the middle line */

        rect(s_ref, x0, PICKER_PAGE_Y, PICKER_PAGE_W, PICKER_PAGE_W, SAVEUI_R, SAVEUI_G, SAVEUI_B);
        for (y = PICKER_PAGE_Y; y < PICKER_PAGE_Y + PICKER_PAGE_W; y++)
            for (x = x0; x < x0 + PICKER_PAGE_W; x++) {
                i = k ? x0 + 17 - x : x - (x0 + 10); /* the point: column 10 (left) or 17 (right) */
                if (i >= 0 && i < PICKER_ARROW && y >= mid - 1 - i && y <= mid + i)
                    rect(s_ref, x, y, 1, 1, 255, 255, 255);
            }
    }
    picker_label(pk->page, label);
    rect(s_ref, BAG_X0 - BAG_PAD, PICKER_LABEL_Y - PICKER_LABEL_PAD,
         font_text_width(label, PICKER_LABEL_SCALE) + 2 * PICKER_LABEL_PAD,
         FONT_H * PICKER_LABEL_SCALE + 2 * PICKER_LABEL_PAD, SETTINGS_BG_R, SETTINGS_BG_G, SETTINGS_BG_B);
    font_draw_bgr8(s_ref, BW, BH, BAG_X0 - BAG_PAD + PICKER_LABEL_PAD, PICKER_LABEL_Y, label,
                   PICKER_LABEL_SCALE, 255, 255, 255);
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

static void draw(const Picker *pk, const Hotbar *hb)
{
    fb_fill_bgr8(s_pic, BW * BH, 80, 150, 60);
    hotbar_draw_bgr8(s_pic, BW, BH, hb, s_atlas);
    picker_draw_bgr8(s_pic, BW, BH, pk, hb, s_atlas);
    expect(pk, hb);
}

/* Gold pixels in the frame spot of picker slot s. */
static int gold_at(int s)
{
    int x0 = BAG_X0 + (s % BAG_COLS) * P, y0 = BAG_Y0 + (s / BAG_COLS) * P;

    return is_rgb(x0 - 1, y0 - 1, SETTINGS_GOLD_R, SETTINGS_GOLD_G, SETTINGS_GOLD_B) &&
           is_rgb(x0 + P, y0 + P, SETTINGS_GOLD_R, SETTINGS_GOLD_G, SETTINGS_GOLD_B);
}

static void test_draw(void)
{
    Picker pk;
    Hotbar hb;
    int white = 0, x, y;

    blocktex_build(s_atlas);
    hotbar_init(&hb);
    picker_init(&pk);
    /* Shut: the tab alone, grey, BLOCKS in white. */
    draw(&pk, &hb);
    CHECK_EQ_INT(unlike(), 0);
    CHECK_EQ_INT(is_rgb(BAG_TAB_X, BAG_TAB_Y, SAVEUI_R, SAVEUI_G, SAVEUI_B), 1);
    for (y = BAG_TAB_Y; y < BAG_TAB_Y + BAG_TAB_H; y++)
        for (x = BAG_TAB_X; x < BAG_TAB_X + BAG_TAB_W; x++)
            white += is_rgb(x, y, 255, 255, 255);
    CHECK_EQ_INT(white > 100, 1); /* six letters, not BAG's three */
    CHECK_EQ_INT(is_rgb(sx(0), sy(0), 80, 150, 60), 1);
    CHECK_EQ_INT(is_rgb(px(0), PICKER_PAGE_Y + 1, 80, 150, 60), 1);
    /* Open on page 1, grass chosen: the gold frame round grass, slot 0. */
    pk.open = true;
    draw(&pk, &hb);
    CHECK_EQ_INT(unlike(), 0);
    CHECK_EQ_INT(is_rgb(BAG_TAB_X, BAG_TAB_Y, BAG_OPEN_R, BAG_OPEN_G, BAG_OPEN_B), 1);
    CHECK_EQ_INT(is_rgb(BAG_X0 - BAG_PAD, BAG_Y0 - BAG_PAD, SETTINGS_BG_R, SETTINGS_BG_G, SETTINGS_BG_B), 1);
    CHECK_EQ_INT(gold_at(0), 1);
    CHECK_EQ_INT(gold_at(1), 0);
    CHECK_EQ_INT(is_rgb(px(0) - PICKER_PAGE_W / 2, PICKER_PAGE_Y, SAVEUI_R, SAVEUI_G, SAVEUI_B), 1);
    CHECK_EQ_INT(is_rgb(px(1) - PICKER_PAGE_W / 2, PICKER_PAGE_Y, SAVEUI_R, SAVEUI_G, SAVEUI_B), 1);
    /* The back arrow points left: white at its point, grey past it; the on
     * arrow points right. */
    CHECK_EQ_INT(is_rgb(px(0) - 4, py() - 1, 255, 255, 255), 1);
    CHECK_EQ_INT(is_rgb(px(0) - 5, py() - 1, SAVEUI_R, SAVEUI_G, SAVEUI_B), 1);
    CHECK_EQ_INT(is_rgb(px(0) + 3, py() - 8, 255, 255, 255), 1);
    CHECK_EQ_INT(is_rgb(px(1) + 3, py() - 1, 255, 255, 255), 1);
    CHECK_EQ_INT(is_rgb(px(1) + 4, py() - 1, SAVEUI_R, SAVEUI_G, SAVEUI_B), 1);
    CHECK_EQ_INT(is_rgb(px(1) - 4, py() + 7, 255, 255, 255), 1);
    CHECK_EQ_INT(is_rgb(BAG_X0 - BAG_PAD, PICKER_LABEL_Y - PICKER_LABEL_PAD, SETTINGS_BG_R, SETTINGS_BG_G,
                        SETTINGS_BG_B), 1);
    /* The torch chosen: its frame moves to slot 3. */
    hb.chosen = 3;
    draw(&pk, &hb);
    CHECK_EQ_INT(unlike(), 0);
    CHECK_EQ_INT(gold_at(3) && !gold_at(0), 1);
    /* Page 2: its blocks, the frame on one of them; PAGE 2 OF M. */
    pk.page = 1;
    hb.chosen = 0;
    hb.block[0] = picker_block(PICKER_PER_PAGE + 2);
    draw(&pk, &hb);
    CHECK_EQ_INT(unlike(), 0);
    CHECK_EQ_INT(gold_at(2) && !gold_at(0), 1);
    /* An empty chosen slot: no frame anywhere, not even round the last
     * page's empty slots (air is not in the picker). */
    hb.block[0] = BLOCK_AIR;
    pk.page = picker_pages() - 1;
    draw(&pk, &hb);
    CHECK_EQ_INT(unlike(), 0);
    CHECK_EQ_INT(gold_at(0) || gold_at(1) || gold_at(26), 0);
}

void test_picker(void)
{
    test_list();
    test_layout();
    test_touch();
    test_draw();
}
