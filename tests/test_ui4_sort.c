#include <string.h>

#include "bag.h"
#include "block.h"
#include "bucket.h"
#include "chest.h"
#include "font.h"
#include "hud.h"
#include "invsort.h"
#include "item.h"
#include "saveui.h"
#include "test.h"
#include "test_mp.h"
#include "tool.h"

/* UI-4: SORT for the bag and a chest's screen, and a held slot tapped
 * again moving its stack across (invsort.h). */

#define BW 320
#define BH 240
#define P HOTBAR_PITCH

static Bag s_bag;
static Hotbar s_hb;
static Boxes s_bs;
static Chest s_c;
static unsigned char s_pic[BW * BH * 3];

static void empty(void)
{
    int k;

    bag_init(&s_bag);
    hotbar_init(&s_hb);
    for (k = 0; k < HOTBAR_SLOTS; k++) {
        s_hb.block[k] = BLOCK_AIR;
        s_hb.count[k] = 0;
    }
    box_init(&s_bs);
    chest_init(&s_c);
}

static int total(const int *block, const int *count, int n, int id)
{
    int i, t = 0;

    for (i = 0; i < n; i++)
        if (block[i] == id)
            t += count[i];
    return t;
}

static void sorted(void)
{
    int b[12] = {BLOCK_DIRT, BLOCK_AIR, ITEM_STICK, BLOCK_DIRT, ITEM_WOOD_PICKAXE, BLOCK_DIRT,
                 ITEM_WOOD_PICKAXE, ITEM_STICK, ITEM_BUCKET, ITEM_BUCKET, BLOCK_AIR, ITEM_WATER_BUCKET};
    int n[12] = {10, 0, 5, 60, 30, 3, 59, 64, 10, 10, 0, 1};
    int i;

    CHECK_EQ_INT((int)BLOCK_DIRT < (int)ITEM_STICK && ITEM_STICK < ITEM_WOOD_PICKAXE && ITEM_WOOD_PICKAXE < ITEM_BUCKET, 1);
    inv_sort(b, n, 12);
    /* Stacks of a kind together, as full as they go, in id order, empties last. */
    CHECK_EQ_INT(b[0] == BLOCK_DIRT && n[0] == STACK_MAX, 1);
    CHECK_EQ_INT(b[1] == BLOCK_DIRT && n[1] == 73 - STACK_MAX, 1);
    CHECK_EQ_INT(b[2] == ITEM_STICK && n[2] == STACK_MAX, 1);
    CHECK_EQ_INT(b[3] == ITEM_STICK && n[3] == 69 - STACK_MAX, 1);
    /* Tools never stack: each keeps its own uses, in the order they were. */
    CHECK_EQ_INT(b[4] == ITEM_WOOD_PICKAXE && n[4] == 30, 1);
    CHECK_EQ_INT(b[5] == ITEM_WOOD_PICKAXE && n[5] == 59, 1);
    /* A bucket's own limit. */
    CHECK_EQ_INT(b[6] == ITEM_BUCKET && n[6] == BUCKET_STACK, 1);
    CHECK_EQ_INT(b[7] == ITEM_BUCKET && n[7] == 20 - BUCKET_STACK, 1);
    CHECK_EQ_INT(b[8] == ITEM_WATER_BUCKET && n[8] == 1, 1);
    for (i = 9; i < 12; i++)
        CHECK_EQ_INT(b[i] == BLOCK_AIR && n[i] == 0, 1);
    /* Nothing lost or made. */
    CHECK_EQ_INT(total(b, n, 12, BLOCK_DIRT), 73);
    CHECK_EQ_INT(total(b, n, 12, ITEM_STICK), 69);
    CHECK_EQ_INT(total(b, n, 12, ITEM_BUCKET), 20);
    /* Sorted again: the same. */
    {
        int b2[12], n2[12];

        memcpy(b2, b, sizeof b);
        memcpy(n2, n, sizeof n);
        inv_sort(b2, n2, 12);
        CHECK_EQ_INT(memcmp(b2, b, sizeof b) == 0 && memcmp(n2, n, sizeof n) == 0, 1);
    }
}

static void stray(void) /* a stray count on an empty slot: dropped, never sorted in */
{
    int bb[3] = {BLOCK_AIR, BLOCK_DIRT, BLOCK_AIR}, bn[3] = {5, 1, 0};

    inv_sort(bb, bn, 3);
    CHECK_EQ_INT(bb[0] == BLOCK_DIRT && bn[0] == 1 && bb[1] == BLOCK_AIR && bn[1] == 0, 1);
}

static void moved(void)
{
    int b[4] = {BLOCK_DIRT, BLOCK_AIR, BLOCK_DIRT, BLOCK_STONE};
    int n[4] = {STACK_MAX, 0, 60, 5};
    int id = BLOCK_DIRT, k = 10, tool = ITEM_WOOD_PICKAXE, uses = 7;

    /* Onto its kind first (slot 2 has room for 4), then the first empty one. */
    CHECK_EQ_INT(inv_move_into(&id, &k, b, n, 4), 1);
    CHECK_EQ_INT(n[2], STACK_MAX);
    CHECK_EQ_INT(b[1] == BLOCK_DIRT && n[1] == 6, 1);
    CHECK_EQ_INT(n[0], STACK_MAX);
    CHECK_EQ_INT(id == BLOCK_AIR && k == 0, 1);
    /* No room: nothing moves, the stack stays. */
    id = BLOCK_DIRT;
    k = 70;
    b[1] = BLOCK_STONE;
    CHECK_EQ_INT(inv_move_into(&id, &k, b, n, 4), 0);
    CHECK_EQ_INT(id == BLOCK_DIRT && k == 70, 1);
    /* Room for some: the rest stays. */
    b[3] = BLOCK_DIRT;
    n[3] = 60;
    CHECK_EQ_INT(inv_move_into(&id, &k, b, n, 4), 1);
    CHECK_EQ_INT(n[3] == STACK_MAX && id == BLOCK_DIRT && k == 66, 1);
    /* A tool never goes onto another. */
    b[1] = ITEM_WOOD_PICKAXE;
    n[1] = 3;
    CHECK_EQ_INT(inv_move_into(&tool, &uses, b, n, 4), 0);
    CHECK_EQ_INT(n[1] == 3 && uses == 7, 1);
    id = BLOCK_AIR;
    k = 0;
    CHECK_EQ_INT(inv_move_into(&id, &k, b, n, 4), 0);
    { /* A bucket's own limit. */
        int bb[2] = {ITEM_BUCKET, BLOCK_AIR}, bn[2] = {10, 0}, bid = ITEM_BUCKET, bk = 10;

        CHECK_EQ_INT(inv_move_into(&bid, &bk, bb, bn, 2), 1);
        CHECK_EQ_INT(bn[0] == BUCKET_STACK && bb[1] == ITEM_BUCKET && bn[1] == 20 - BUCKET_STACK, 1);
    }
}

static void bag_taps(void)
{
    empty();
    s_bag.block[0] = BLOCK_STONE;
    s_bag.count[0] = 3;
    s_bag.block[5] = BLOCK_DIRT;
    s_bag.count[5] = 2;
    s_bag.block[9] = BLOCK_STONE;
    s_bag.count[9] = 4;
    s_hb.block[0] = BLOCK_STONE;
    s_hb.count[0] = 1;
    /* Shut: SORT is not the bag's. */
    CHECK_EQ_INT(bag_touch(&s_bag, &s_hb, INVSORT_BAG_X + 2, INVSORT_BAG_Y + 2), 0);
    CHECK_EQ_INT(s_bag.block[0] == BLOCK_STONE && s_bag.block[5] == BLOCK_DIRT, 1);
    s_bag.open = true;
    s_bag.held = BAG_NONE;
    CHECK_EQ_INT(bag_touch(&s_bag, &s_hb, INVSORT_BAG_X + 2, INVSORT_BAG_Y + 2), 1);
    CHECK_EQ_INT(s_bag.block[0] == BLOCK_DIRT && s_bag.count[0] == 2, 1);
    CHECK_EQ_INT(s_bag.block[1] == BLOCK_STONE && s_bag.count[1] == 7, 1);
    CHECK_EQ_INT(s_bag.block[2], BLOCK_AIR);
    CHECK_EQ_INT(s_bag.held, BAG_NONE);
    CHECK_EQ_INT(s_hb.block[0] == BLOCK_STONE && s_hb.count[0] == 1, 1); /* the hotbar never sorted */
    /* A bag slot held, then MOVE (the same button): into the hotbar, onto
     * its kind first. */
    CHECK_EQ_INT(bag_touch(&s_bag, &s_hb, BAG_X0 + P + 5, BAG_Y0 + 5), 1);
    CHECK_EQ_INT(s_bag.held, 1);
    CHECK_EQ_INT(bag_touch(&s_bag, &s_hb, INVSORT_BAG_X + 2, INVSORT_BAG_Y + 2), 1);
    CHECK_EQ_INT(s_hb.block[0] == BLOCK_STONE && s_hb.count[0] == 8, 1);
    CHECK_EQ_INT(s_bag.block[1] == BLOCK_AIR && s_bag.count[1] == 0, 1);
    CHECK_EQ_INT(s_bag.held, BAG_NONE);
    /* The held slot tapped again still only lets go (as before UI-4). */
    s_hb.block[3] = BLOCK_DIRT;
    s_hb.count[3] = 5;
    CHECK_EQ_INT(bag_touch(&s_bag, &s_hb, HOTBAR_X0 + 3 * P + 5, HOTBAR_Y0 + 5), 1);
    CHECK_EQ_INT(bag_touch(&s_bag, &s_hb, HOTBAR_X0 + 3 * P + 5, HOTBAR_Y0 + 5), 1);
    CHECK_EQ_INT(s_hb.count[3] == 5 && s_bag.count[0] == 2 && s_bag.held == BAG_NONE, 1);
    /* A hotbar slot held, then MOVE: into the bag. */
    CHECK_EQ_INT(bag_touch(&s_bag, &s_hb, HOTBAR_X0 + 3 * P + 5, HOTBAR_Y0 + 5), 1);
    CHECK_EQ_INT(bag_touch(&s_bag, &s_hb, INVSORT_BAG_X + 2, INVSORT_BAG_Y + 2), 1);
    CHECK_EQ_INT(s_bag.block[0] == BLOCK_DIRT && s_bag.count[0] == 7, 1);
    CHECK_EQ_INT(s_hb.block[3], BLOCK_AIR);
    /* An empty slot held, then MOVE: nothing moves, nothing sorts. */
    s_bag.block[20] = BLOCK_STONE;
    s_bag.count[20] = 1;
    CHECK_EQ_INT(bag_touch(&s_bag, &s_hb, BAG_X0 + 8 * P + 5, BAG_Y0 + 2 * P + 5), 1);
    CHECK_EQ_INT(bag_touch(&s_bag, &s_hb, INVSORT_BAG_X + 2, INVSORT_BAG_Y + 2), 1);
    CHECK_EQ_INT(s_bag.block[26] == BLOCK_AIR && s_bag.held == BAG_NONE, 1);
    CHECK_EQ_INT(s_bag.block[20] == BLOCK_STONE && s_bag.block[1] == BLOCK_AIR, 1);
    s_bag.block[20] = BLOCK_AIR;
    s_bag.count[20] = 0;
    /* Two different slots: still a move between them (as before UI-4). */
    CHECK_EQ_INT(bag_touch(&s_bag, &s_hb, BAG_X0 + 5, BAG_Y0 + 5), 1);
    CHECK_EQ_INT(bag_touch(&s_bag, &s_hb, BAG_X0 + 4 * P + 5, BAG_Y0 + 5), 1);
    CHECK_EQ_INT(s_bag.block[4] == BLOCK_DIRT && s_bag.block[0] == BLOCK_AIR, 1);
}

static Box *chest_at(int x)
{
    CHECK_EQ_INT(chest_open(&s_c, &s_bs, x, 0, 0), 1);
    return box_at(&s_bs, x, 0, 0);
}

static void chest_taps(void)
{
    Box *b, *b2;
    int i;

    empty();
    b = chest_at(0);
    b->block[3] = BLOCK_DIRT;
    b->count[3] = 9;
    b->block[7] = BLOCK_STONE;
    b->count[7] = 2;
    b->block[20] = BLOCK_DIRT;
    b->count[20] = 1;
    s_bag.block[2] = BLOCK_STONE;
    s_bag.count[2] = 1;
    /* SORT sorts the chest, not the bag. */
    CHECK_EQ_INT(invsort_chest_sorts(&s_c), 1);
    CHECK_EQ_INT(chest_touch(&s_c, &s_bs, &s_bag, &s_hb, INVSORT_CHEST_X + 2, INVSORT_CHEST_Y + 2), 1);
    CHECK_EQ_INT(b->block[0] == BLOCK_DIRT && b->count[0] == 10, 1);
    CHECK_EQ_INT(b->block[1] == BLOCK_STONE && b->count[1] == 2, 1);
    CHECK_EQ_INT(b->block[3] == BLOCK_AIR && b->block[20] == BLOCK_AIR, 1);
    CHECK_EQ_INT(s_bag.block[2] == BLOCK_STONE, 1);
    /* Under BAG: SORT sorts the bag. */
    CHECK_EQ_INT(chest_touch(&s_c, &s_bs, &s_bag, &s_hb, BAG_TAB_X + 2, BAG_TAB_Y + 2), 1);
    CHECK_EQ_INT(chest_touch(&s_c, &s_bs, &s_bag, &s_hb, INVSORT_CHEST_X + 2, INVSORT_CHEST_Y + 2), 1);
    CHECK_EQ_INT(s_bag.block[0] == BLOCK_STONE && s_bag.block[2] == BLOCK_AIR, 1);
    CHECK_EQ_INT(b->block[0] == BLOCK_DIRT, 1);
    /* Back to the chest: held tapped again only lets go; held, then MOVE,
     * a chest slot's stack goes into the bag. */
    CHECK_EQ_INT(chest_touch(&s_c, &s_bs, &s_bag, &s_hb, BAG_TAB_X + 2, BAG_TAB_Y + 2), 1);
    CHECK_EQ_INT(chest_touch(&s_c, &s_bs, &s_bag, &s_hb, BAG_X0 + P + 5, BAG_Y0 + 5), 1);
    CHECK_EQ_INT(chest_touch(&s_c, &s_bs, &s_bag, &s_hb, BAG_X0 + P + 5, BAG_Y0 + 5), 1);
    CHECK_EQ_INT(s_c.held == CHEST_NONE && b->block[1] == BLOCK_STONE && s_bag.count[0] == 1, 1);
    CHECK_EQ_INT(chest_touch(&s_c, &s_bs, &s_bag, &s_hb, BAG_X0 + P + 5, BAG_Y0 + 5), 1);
    CHECK_EQ_INT(s_c.held, 1);
    CHECK_EQ_INT(chest_touch(&s_c, &s_bs, &s_bag, &s_hb, INVSORT_CHEST_X + 2, INVSORT_CHEST_Y + 2), 1);
    CHECK_EQ_INT(s_bag.block[0] == BLOCK_STONE && s_bag.count[0] == 3, 1);
    CHECK_EQ_INT(b->block[1] == BLOCK_AIR && s_c.held == CHEST_NONE, 1);
    /* The bag full: the rest into the hotbar. */
    for (i = 1; i < BAG_SLOTS; i++) {
        s_bag.block[i] = BLOCK_COBBLESTONE;
        s_bag.count[i] = STACK_MAX;
    }
    CHECK_EQ_INT(chest_touch(&s_c, &s_bs, &s_bag, &s_hb, BAG_X0 + 5, BAG_Y0 + 5), 1);
    CHECK_EQ_INT(chest_touch(&s_c, &s_bs, &s_bag, &s_hb, INVSORT_CHEST_X + 2, INVSORT_CHEST_Y + 2), 1);
    CHECK_EQ_INT(s_hb.block[0] == BLOCK_DIRT && s_hb.count[0] == 10, 1);
    CHECK_EQ_INT(b->block[0], BLOCK_AIR);
    /* A hotbar slot held, then MOVE: into the chest. */
    CHECK_EQ_INT(chest_touch(&s_c, &s_bs, &s_bag, &s_hb, HOTBAR_X0 + 5, HOTBAR_Y0 + 5), 1);
    CHECK_EQ_INT(chest_touch(&s_c, &s_bs, &s_bag, &s_hb, INVSORT_CHEST_X + 2, INVSORT_CHEST_Y + 2), 1);
    CHECK_EQ_INT(b->block[0] == BLOCK_DIRT && b->count[0] == 10 && s_hb.block[0] == BLOCK_AIR, 1);
    /* A double chest's other half shown: into that half. */
    s_c.twin = true;
    s_c.tx = 1;
    b2 = box_get(&s_bs, 1, 0, 0);
    CHECK_EQ_INT(b2 != NULL, 1);
    if (b2 == NULL)
        return;
    s_c.page = 1;
    s_hb.block[2] = BLOCK_STONE;
    s_hb.count[2] = 6;
    CHECK_EQ_INT(chest_touch(&s_c, &s_bs, &s_bag, &s_hb, HOTBAR_X0 + 2 * P + 5, HOTBAR_Y0 + 5), 1);
    CHECK_EQ_INT(chest_touch(&s_c, &s_bs, &s_bag, &s_hb, INVSORT_CHEST_X + 2, INVSORT_CHEST_Y + 2), 1);
    CHECK_EQ_INT(b2->block[0] == BLOCK_STONE && b2->count[0] == 6, 1);
    CHECK_EQ_INT(b->block[1], BLOCK_AIR);
    /* SORT on the other half sorts that half. */
    b2->block[5] = BLOCK_DIRT;
    b2->count[5] = 1;
    CHECK_EQ_INT(chest_touch(&s_c, &s_bs, &s_bag, &s_hb, INVSORT_CHEST_X + 2, INVSORT_CHEST_Y + 2), 1);
    CHECK_EQ_INT(b2->block[0] == BLOCK_DIRT && b2->block[1] == BLOCK_STONE, 1);
    CHECK_EQ_INT(b->block[0] == BLOCK_DIRT && b->count[0] == 10, 1);
    /* A furnace's screen: no SORT or MOVE on its panel; a held slot, then
     * where the button would be, only lets go. */
    s_c.twin = false;
    s_c.page = 0;
    s_c.oven = true;
    CHECK_EQ_INT(invsort_chest_sorts(&s_c), 0);
    CHECK_EQ_INT(invsort_chest_moves(&s_c), 0);
    s_hb.block[4] = BLOCK_DIRT;
    s_hb.count[4] = 3;
    CHECK_EQ_INT(chest_touch(&s_c, &s_bs, &s_bag, &s_hb, HOTBAR_X0 + 4 * P + 5, HOTBAR_Y0 + 5), 1);
    CHECK_EQ_INT(chest_touch(&s_c, &s_bs, &s_bag, &s_hb, INVSORT_CHEST_X + 2, INVSORT_CHEST_Y + 2), 1);
    CHECK_EQ_INT(s_hb.block[4] == BLOCK_DIRT && s_hb.count[4] == 3 && s_c.held == CHEST_NONE, 1);
    b->block[5] = BLOCK_STONE;
    b->count[5] = 1;
    CHECK_EQ_INT(chest_touch(&s_c, &s_bs, &s_bag, &s_hb, INVSORT_CHEST_X + 2, INVSORT_CHEST_Y + 2), 1);
    CHECK_EQ_INT(b->block[0] == BLOCK_DIRT && b->count[0] == 10 && b->block[5] == BLOCK_STONE, 1);
    b->block[5] = BLOCK_AIR;
    b->count[5] = 0;
    s_c.bag_view = true; /* its BAG view: SORT (never MOVE) sorts the bag */
    CHECK_EQ_INT(invsort_chest_sorts(&s_c), 1);
    s_bag.block[26] = BLOCK_STONE;
    s_bag.count[26] = 1;
    CHECK_EQ_INT(chest_touch(&s_c, &s_bs, &s_bag, &s_hb, HOTBAR_X0 + 4 * P + 5, HOTBAR_Y0 + 5), 1);
    CHECK_EQ_INT(chest_touch(&s_c, &s_bs, &s_bag, &s_hb, INVSORT_CHEST_X + 2, INVSORT_CHEST_Y + 2), 1);
    CHECK_EQ_INT(s_bag.block[26] == BLOCK_AIR && s_hb.count[4] == 3 && s_c.held == CHEST_NONE, 1);
    s_c.oven = false;
    s_c.table = true;
    s_c.bag_view = false;
    CHECK_EQ_INT(invsort_chest_sorts(&s_c) || invsort_chest_moves(&s_c), 0);
    s_c.table = false;
    s_c.anvil = true;
    CHECK_EQ_INT(invsort_chest_sorts(&s_c) || invsort_chest_moves(&s_c), 0);
    s_c.anvil = false;
    s_c.other = BLOCK_HOPPER;
    CHECK_EQ_INT(invsort_chest_sorts(&s_c) || invsort_chest_moves(&s_c), 0);
    s_c.other = 0;
    s_c.barrel = true;
    CHECK_EQ_INT(invsort_chest_sorts(&s_c) && invsort_chest_moves(&s_c), 1);
    s_c.open = false;
    CHECK_EQ_INT(invsort_chest_sorts(&s_c) || invsort_chest_moves(&s_c), 0);
    s_c.bag_view = true;
    CHECK_EQ_INT(invsort_chest_sorts(&s_c), 0);
}

static int px_rgb(int x, int y)
{
    const unsigned char *q = s_pic + (x * BH + (BH - 1 - y)) * 3;

    return (q[2] << 16) | (q[1] << 8) | q[0];
}

/* Is the button's box the same in a and b? */
static int same_btn(const unsigned char *a, const unsigned char *b, int x0, int y0, int bw, int bh)
{
    int x, y;

    for (x = x0; x < x0 + bw; x++)
        for (y = y0; y < y0 + bh; y++) {
            int i = (x * BH + (BH - 1 - y)) * 3;

            if (memcmp(a + i, b + i, 3) != 0)
                return 0;
        }
    return 1;
}

static void drawn(void)
{
    static uint32_t atlas[64 * 64 * 16];
    int grey = (SAVEUI_R << 16) | (SAVEUI_G << 8) | SAVEUI_B;

    /* Where they go: clear of the experience number and the bag, and of
     * the longest name on a screen that sorts its panel. */
    CHECK_EQ_INT(INVSORT_BAG_Y > HUD_XP_TEXT_Y + FONT_H - 1, 1);
    CHECK_EQ_INT(INVSORT_BAG_Y + INVSORT_BAG_H <= BAG_Y0 - BAG_PAD, 1);
    CHECK_EQ_INT(INVSORT_BAG_X + INVSORT_BAG_W <= BW, 1);
    CHECK_EQ_INT(CHEST_LABEL_X + font_text_width("BARREL", 2) < INVSORT_CHEST_X, 1);
    CHECK_EQ_INT(INVSORT_CHEST_X + INVSORT_CHEST_W <= CHEST_MORE_X, 1);
    empty();
    memset(s_pic, 0, sizeof s_pic);
    bag_draw_bgr8(s_pic, BW, BH, &s_bag, atlas);
    CHECK_EQ_INT(px_rgb(INVSORT_BAG_X + 1, INVSORT_BAG_Y + 1), 0); /* shut: none */
    s_bag.open = true;
    bag_draw_bgr8(s_pic, BW, BH, &s_bag, atlas);
    CHECK_EQ_INT(px_rgb(INVSORT_BAG_X + 1, INVSORT_BAG_Y + 1), grey);
    CHECK_EQ_INT(px_rgb(INVSORT_BAG_X + INVSORT_BAG_W - 2, INVSORT_BAG_Y + INVSORT_BAG_H - 2), grey);
    { /* Nothing held: SORT; a slot held: MOVE, and the two differ. */
        static unsigned char ref[sizeof s_pic], mv[sizeof s_pic];

        invsort_button_bgr8(ref, BW, BH, INVSORT_BAG_X, INVSORT_BAG_Y, INVSORT_BAG_W, INVSORT_BAG_H, false);
        invsort_button_bgr8(mv, BW, BH, INVSORT_BAG_X, INVSORT_BAG_Y, INVSORT_BAG_W, INVSORT_BAG_H, true);
        CHECK_EQ_INT(same_btn(s_pic, ref, INVSORT_BAG_X, INVSORT_BAG_Y, INVSORT_BAG_W, INVSORT_BAG_H), 1);
        CHECK_EQ_INT(same_btn(mv, ref, INVSORT_BAG_X, INVSORT_BAG_Y, INVSORT_BAG_W, INVSORT_BAG_H), 0);
        s_bag.held = 4;
        bag_draw_bgr8(s_pic, BW, BH, &s_bag, atlas);
        CHECK_EQ_INT(same_btn(s_pic, mv, INVSORT_BAG_X, INVSORT_BAG_Y, INVSORT_BAG_W, INVSORT_BAG_H), 1);
        s_bag.held = BAG_NONE;
        chest_at(0);
        s_c.held = CHEST_HOTBAR + 1;
        invsort_button_bgr8(mv, BW, BH, INVSORT_CHEST_X, INVSORT_CHEST_Y, INVSORT_CHEST_W, INVSORT_CHEST_H, true);
        chest_draw_bgr8(s_pic, BW, BH, &s_c, &s_bs, &s_bag, atlas);
        CHECK_EQ_INT(same_btn(s_pic, mv, INVSORT_CHEST_X, INVSORT_CHEST_Y, INVSORT_CHEST_W, INVSORT_CHEST_H), 1);
        s_c.oven = true; /* a furnace's BAG view: SORT only, even with a slot held */
        s_c.bag_view = true;
        invsort_button_bgr8(ref, BW, BH, INVSORT_CHEST_X, INVSORT_CHEST_Y, INVSORT_CHEST_W, INVSORT_CHEST_H, false);
        chest_draw_bgr8(s_pic, BW, BH, &s_c, &s_bs, &s_bag, atlas);
        CHECK_EQ_INT(same_btn(s_pic, ref, INVSORT_CHEST_X, INVSORT_CHEST_Y, INVSORT_CHEST_W, INVSORT_CHEST_H), 1);
        s_c.oven = false;
        s_c.bag_view = false;
        s_c.held = CHEST_NONE;
    }
    memset(s_pic, 0, sizeof s_pic);
    chest_at(0);
    chest_draw_bgr8(s_pic, BW, BH, &s_c, &s_bs, &s_bag, atlas);
    CHECK_EQ_INT(px_rgb(INVSORT_CHEST_X + 1, INVSORT_CHEST_Y + 1), grey);
    memset(s_pic, 0, sizeof s_pic);
    s_c.oven = true;
    chest_draw_bgr8(s_pic, BW, BH, &s_c, &s_bs, &s_bag, atlas);
    CHECK_EQ_INT(px_rgb(INVSORT_CHEST_X + 1, INVSORT_CHEST_Y + 1), 0); /* a furnace's: none */
}

void test_ui4_sort(void)
{
    sorted();
    stray();
    moved();
    bag_taps();
    chest_taps();
    drawn();
}
