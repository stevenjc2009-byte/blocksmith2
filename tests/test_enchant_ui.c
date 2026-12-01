#include <string.h>

#include "block.h"
#include "blocktex.h"
#include "bottom.h"
#include "enchant.h"
#include "enchant_ui.h"
#include "item.h"
#include "test.h"
#include "tool.h"
#include "use.h"

/* sto-: an enchanting table's screen (enchant_ui.h): its one slot, its
 * three offers and their costs taken from the player's levels (xp.h), the
 * bottom screen's taps reaching it, its drawing, and the mark on an
 * enchanted tool's slot (hotbar.h). */

#define BW 320
#define BH 240
#define P HOTBAR_PITCH
#define TX 40
#define TY 64
#define TZ 40

static unsigned char s_pic[BW * BH * 3];
static uint32_t s_atlas[BLOCKTEX_SIZE * BLOCKTEX_SIZE];
static Settings s_set;
static GameRules s_rules;
static Hotbar s_hb;
static Bag s_bag;
static Picker s_picker;
static Survival s_sv;
static Craft s_craft;
static Chest s_c;
static Boxes s_bs;
static BottomParts s_bp;

static void setup(void)
{
    int k;

    settings_init(&s_set);
    s_rules.mode = GAMEMODE_SURVIVAL;
    s_rules.death = DEATH_NORMAL;
    hotbar_init(&s_hb);
    for (k = 0; k < HOTBAR_SLOTS; k++) {
        s_hb.block[k] = BLOCK_AIR;
        s_hb.count[k] = 0;
    }
    bag_init(&s_bag);
    picker_init(&s_picker);
    survival_init(&s_sv, 64.0f);
    craft_init(&s_craft);
    chest_init(&s_c);
    box_init(&s_bs);
    s_bp.settings = &s_set;
    s_bp.rules = &s_rules;
    s_bp.hotbar = &s_hb;
    s_bp.bag = &s_bag;
    s_bp.picker = &s_picker;
    s_bp.survival = &s_sv;
    s_bp.atlas = s_atlas;
    s_bp.craft = &s_craft;
    s_bp.chest = &s_c;
    s_bp.boxes = &s_bs;
    s_bp.map = NULL;
    use_open_chest(&s_c, &s_bs, &s_craft, &s_hb, &s_bag, &s_rules, BLOCK_ENCHANT_TABLE, TX, TY, TZ);
}

static int sx(int s) { return BAG_X0 + (s % BAG_COLS) * P + P / 2; }
static int sy(int s) { return BAG_Y0 + (s / BAG_COLS) * P + P / 2; }
static int hx(int k) { return HOTBAR_X0 + k * P + P / 2; }
#define HY (HOTBAR_Y0 + P / 2)
static int oy(int k) { return BAG_Y0 + k * P + 2 + ENCHANT_UI_H / 2; }
#define OX (ENCHANT_UI_X + ENCHANT_UI_W / 2)

static void tap(int x, int y)
{
    bottom_touch(&s_bp, x, y);
}

static Box *table(void)
{
    return box_at(&s_bs, TX, TY, TZ);
}

static void slot(void)
{
    int k, none = 0;

    for (k = 0; k < BAG_SLOTS; k++)
        none += enchant_ui_slot(k) == CHEST_NONE;
    CHECK_EQ_INT(enchant_ui_slot(ENCHANT_UI_TOOL_CELL) == 0 && none == BAG_SLOTS - 1, 1);
    CHECK_EQ_INT(enchant_ui_slot_ok(BLOCK_AIR) && enchant_ui_slot_ok(ITEM_STONE_PICKAXE), 1);
    CHECK_EQ_INT(enchant_ui_slot_ok(BLOCK_COBBLESTONE) || enchant_ui_slot_ok(ITEM_FISHING_ROD) ||
                     enchant_ui_slot_ok(ench_apply(ITEM_STONE_PICKAXE, ENCH_EFFICIENCY, 1)),
                 0);
    CHECK_EQ_INT(enchant_ui_offer_at(OX, oy(0)), 0);
    CHECK_EQ_INT(enchant_ui_offer_at(OX, oy(2)), 2);
    CHECK_EQ_INT(enchant_ui_offer_at(ENCHANT_UI_X - 1, oy(1)), -1);
    CHECK_EQ_INT(enchant_ui_offer_at(ENCHANT_UI_X + ENCHANT_UI_W, oy(1)), -1);
    CHECK_EQ_INT(enchant_ui_offer_at(OX, BAG_Y0 + P), -1); /* between two */

    setup();
    CHECK_EQ_INT(s_c.open && s_c.table && !s_c.barrel && !s_c.oven, 1);
    CHECK_EQ_INT(chest_gone(&s_c, TX, TY, TZ, BLOCK_ENCHANT_TABLE), 0);
    CHECK_EQ_INT(chest_gone(&s_c, TX, TY, TZ, BLOCK_CHEST), 1);
    s_hb.block[0] = ITEM_STONE_PICKAXE;
    s_hb.count[0] = 50;
    s_hb.block[1] = BLOCK_COBBLESTONE;
    s_hb.count[1] = 9;
    tap(hx(1), HY); /* cobblestone: refused */
    tap(sx(ENCHANT_UI_TOOL_CELL), sy(ENCHANT_UI_TOOL_CELL));
    CHECK_EQ_INT(table()->block[0] == BLOCK_AIR && s_hb.count[1] == 9, 1);
    tap(hx(0), HY);
    tap(sx(3), sy(3)); /* any other cell: nothing there */
    CHECK_EQ_INT(table()->block[3], BLOCK_AIR);
    tap(hx(0), HY);
    tap(sx(ENCHANT_UI_TOOL_CELL), sy(ENCHANT_UI_TOOL_CELL));
    CHECK_EQ_INT(table()->block[0] == ITEM_STONE_PICKAXE && table()->count[0] == 50, 1);
    CHECK_EQ_INT(s_hb.block[0], BLOCK_AIR);
}

static void offers(void)
{
    EnchOffer o[ENCH_OFFERS];
    int want;

    setup();
    table()->block[0] = ITEM_STONE_PICKAXE;
    table()->count[0] = 50;
    s_sv.xp_level = 0; /* no levels: nothing happens */
    tap(OX, oy(0));
    CHECK_EQ_INT(table()->block[0] == ITEM_STONE_PICKAXE && s_sv.xp_level == 0 && s_c.open, 1);
    s_sv.xp_level = 2;
    s_sv.xp_points = 5;
    CHECK_EQ_INT(ench_offers(ITEM_STONE_PICKAXE, TX, TY, TZ, 2, o), ENCH_OFFERS);
    tap(OX, oy(2)); /* costs 3: refused */
    CHECK_EQ_INT(table()->block[0] == ITEM_STONE_PICKAXE && s_sv.xp_level == 2, 1);
    want = ench_apply(ITEM_STONE_PICKAXE, o[1].kind, o[1].level);
    tap(OX, oy(1)); /* costs 2 */
    CHECK_EQ_INT(table()->block[0], want);
    CHECK_EQ_INT(ench_level(want) == 2 && o[1].cost == 2, 1);
    CHECK_EQ_INT(table()->count[0] == 50 && s_sv.xp_level == 0 && s_sv.xp_points == 5, 1);
    /* Enchanted: no more offers. */
    s_sv.xp_level = 30;
    tap(OX, oy(0));
    CHECK_EQ_INT(table()->block[0] == want && s_sv.xp_level == 30, 1);
    /* Out again, to the hotbar. */
    tap(sx(ENCHANT_UI_TOOL_CELL), sy(ENCHANT_UI_TOOL_CELL));
    tap(hx(4), HY);
    CHECK_EQ_INT(s_hb.block[4] == want && s_hb.count[4] == 50 && table()->block[0] == BLOCK_AIR, 1);
    /* The bag shown: an offer's place is not an offer. */
    s_c.bag_view = true;
    CHECK_EQ_INT(enchant_ui_touch(&s_c, &s_bs, &s_sv, OX, oy(0)), 0);
    s_c.bag_view = false;
    s_c.table = false; /* nor a chest's */
    CHECK_EQ_INT(enchant_ui_touch(&s_c, &s_bs, &s_sv, OX, oy(0)), 0);
}

static const unsigned char *at(int x, int y)
{
    return &s_pic[(x * BH + (BH - 1 - y)) * 3];
}

static int is_rgb(int x, int y, int r, int g, int b)
{
    const unsigned char *p = at(x, y);

    return p[0] == b && p[1] == g && p[2] == r;
}

static void draw(void)
{
    memset(s_pic, 7, sizeof s_pic);
    enchant_ui_draw_bgr8(s_pic, BW, BH, &s_c, &s_bs, &s_sv, s_atlas);
}

/* Is offer k's button lit (one the player can take), or dark? */
static int ok_at(int k)
{
    return is_rgb(ENCHANT_UI_X + 1, BAG_Y0 + k * P + 3, ENCHANT_UI_OK_R, ENCHANT_UI_OK_G,
                  ENCHANT_UI_OK_B);
}

static int no_at(int k)
{
    return is_rgb(ENCHANT_UI_X + 1, BAG_Y0 + k * P + 3, ENCHANT_UI_NO_R, ENCHANT_UI_NO_G,
                  ENCHANT_UI_NO_B);
}

static void drawn(void)
{
    int x0 = HOTBAR_X0 + 2 * P, y0 = HOTBAR_Y0, plain;

    blocktex_build(s_atlas);
    setup();
    draw(); /* empty: the panel, three dark offers */
    CHECK_EQ_INT(is_rgb(BAG_X0 + 2 * P + 5, BAG_Y0 + 5, ENCHANT_UI_R, ENCHANT_UI_G, ENCHANT_UI_B),
                 1);
    CHECK_EQ_INT(no_at(0) && no_at(1) && no_at(2), 1);
    table()->block[0] = ITEM_STONE_AXE;
    table()->count[0] = 10;
    s_sv.xp_level = 2;
    draw(); /* levels for two */
    CHECK_EQ_INT(ok_at(0) && ok_at(1) && no_at(2), 1);
    s_c.bag_view = true;
    draw(); /* the bag's: not drawn */
    CHECK_EQ_INT(is_rgb(BAG_X0 + 2 * P + 5, BAG_Y0 + 5, 7, 7, 7) &&
                     is_rgb(ENCHANT_UI_X + 1, BAG_Y0 + 3, 7, 7, 7),
                 1);
    /* The mark on an enchanted tool's slot, not a plain one's. */
    memset(s_pic, 0, sizeof s_pic);
    hotbar_stack_draw_bgr8(s_pic, BW, BH, x0, y0, ITEM_STONE_AXE, 10);
    plain = is_rgb(x0 + HOTBAR_GLINT_X, y0 + 3, HOTBAR_GLINT_R, HOTBAR_GLINT_G, HOTBAR_GLINT_B);
    CHECK_EQ_INT(plain, 0);
    hotbar_stack_draw_bgr8(s_pic, BW, BH, x0, y0, ench_apply(ITEM_STONE_AXE, ENCH_SHARPNESS, 1),
                           10);
    CHECK_EQ_INT(
        is_rgb(x0 + HOTBAR_GLINT_X, y0 + 3, HOTBAR_GLINT_R, HOTBAR_GLINT_G, HOTBAR_GLINT_B), 1);
    CHECK_EQ_INT(is_rgb(x0 + HOTBAR_GLINT_X + HOTBAR_GLINT / 2, y0 + 3 + HOTBAR_GLINT / 2, 255,
                        255, 255),
                 1);
}

void test_enchant_ui(void)
{
    slot();
    offers();
    drawn();
}
