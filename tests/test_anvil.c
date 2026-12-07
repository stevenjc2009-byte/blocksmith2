#include <string.h>

#include "anvil.h"
#include "anvil_ui.h"
#include "block.h"
#include "blocktex.h"
#include "blocktex_internal.h"
#include "bottom.h"
#include "enchant.h"
#include "item.h"
#include "recipe.h"
#include "test.h"
#include "test_v040.h"
#include "tool.h"
#include "use.h"

/* PLAY-9: the anvil: made, mined, its mending and joining (anvil.h), and
 * its screen (anvil_ui.h) reached by the bottom screen's taps. */

#define P HOTBAR_PITCH
#define AX 30
#define AY 64
#define AZ 30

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
static uint32_t s_atlas[BLOCKTEX_TEXELS];
static unsigned char s_pic[320 * 240 * 3];

static void check_block(void)
{
    int grid[CRAFT_CELLS] = { BLOCK_IRON_BLOCK, BLOCK_IRON_BLOCK, BLOCK_IRON_BLOCK, BLOCK_AIR, ITEM_IRON_INGOT,
                              BLOCK_AIR, ITEM_IRON_INGOT, ITEM_IRON_INGOT, ITEM_IRON_INGOT };
    const Recipe *r = recipe_match(grid);
    int x, y, t, grey = 0;

    CHECK_EQ_INT(BLOCK_ANVIL == BLOCK_POTATOES_RIPE + 1 && BLOCK_ANVIL < BLOCK_COUNT, 1); /* no saved id moves */
    CHECK_EQ_INT(r != NULL && r->out == BLOCK_ANVIL && r->n == 1, 1);
    CHECK_EQ_INT(block_holds(BLOCK_ANVIL) && block_solid(BLOCK_ANVIL), 1);
    CHECK_EQ_INT(tool_wants(BLOCK_ANVIL), TOOL_PICKAXE);
    CHECK_EQ_INT(tool_harvests(BLOCK_ANVIL, BLOCK_AIR), 0); /* by hand it drops nothing */
    CHECK_EQ_INT(tool_harvests(BLOCK_ANVIL, ITEM_WOOD_PICKAXE), 1);
    CHECK_EQ_INT(item_drop_of(BLOCK_ANVIL), BLOCK_ANVIL);
    for (t = TILE_ANVIL_TOP; t <= TILE_ANVIL_SIDE; t++)
        for (y = 0; y < BLOCKTEX_TILE; y++)
            for (x = 0; x < BLOCKTEX_TILE; x++) {
                uint32_t c = blocktex_kit_texel(t, x, y);
                int r8 = (int)(c >> 24), g8 = (int)((c >> 16) & 0xFFu), b8 = (int)((c >> 8) & 0xFFu);

                grey += (c & 0xFFu) == 0xFFu && r8 - g8 < 12 && g8 - r8 < 12 && b8 - r8 < 16 && r8 < 200;
            }
    CHECK_EQ_INT(grey, 2 * BLOCKTEX_TILE * BLOCKTEX_TILE); /* solid iron greys, every texel */
}

static void check_deal(void)
{
    AnvilDeal d;
    int most = tool_uses(ITEM_STONE_PICKAXE), e2 = ench_apply(ITEM_STONE_PICKAXE, ENCH_EFFICIENCY, 2);
    int e3 = ench_apply(ITEM_STONE_PICKAXE, ENCH_EFFICIENCY, 3), u1 = ench_apply(ITEM_STONE_PICKAXE, ENCH_UNBREAKING, 1);

    CHECK_EQ_INT(anvil_material(ITEM_WOOD_AXE), BLOCK_PLANKS);
    CHECK_EQ_INT(anvil_material(ITEM_STONE_SHOVEL), BLOCK_COBBLESTONE);
    CHECK_EQ_INT(anvil_material(ITEM_IRON_PICKAXE), ITEM_IRON_INGOT);
    CHECK_EQ_INT(anvil_material(ench_apply(ITEM_GOLD_SWORD, ENCH_LOOTING, 1)), ITEM_GOLD_INGOT);
    CHECK_EQ_INT(anvil_material(ITEM_DIAMOND_HOE), ITEM_DIAMOND);
    CHECK_EQ_INT(anvil_material(ITEM_FISHING_ROD) | anvil_material(ITEM_SHEARS) | anvil_material(BLOCK_STONE), BLOCK_AIR);
    /* mending: a quarter a piece, as many as it needs */
    CHECK_EQ_INT(anvil_deal(ITEM_STONE_PICKAXE, 10, BLOCK_COBBLESTONE, 64, &d), 1);
    CHECK_EQ_INT(d.out == ITEM_STONE_PICKAXE && d.count == most && d.used == 4 && d.cost == 4, 1);
    CHECK_EQ_INT(anvil_deal(e2, most - 5, BLOCK_COBBLESTONE, 64, &d), 1);
    CHECK_EQ_INT(d.out == e2 && d.count == most && d.used == 1 && d.cost == 1, 1);
    CHECK_EQ_INT(anvil_deal(ITEM_STONE_PICKAXE, 10, BLOCK_COBBLESTONE, 1, &d), 1);
    CHECK_EQ_INT(d.count == 10 + most / ANVIL_MEND_PARTS && d.used == 1, 1);
    CHECK_EQ_INT(anvil_deal(ITEM_STONE_PICKAXE, most, BLOCK_COBBLESTONE, 64, &d), 0); /* not worn */
    CHECK_EQ_INT(anvil_deal(ITEM_STONE_PICKAXE, 10, BLOCK_PLANKS, 64, &d), 0); /* not its stuff */
    CHECK_EQ_INT(anvil_deal(ITEM_STONE_PICKAXE, 10, BLOCK_AIR, 0, &d), 0);
    CHECK_EQ_INT(anvil_deal(BLOCK_COBBLESTONE, 10, BLOCK_COBBLESTONE, 10, &d), 0);
    /* joining: both uses and an eighth, enchantments kept or raised */
    CHECK_EQ_INT(anvil_deal(ITEM_STONE_PICKAXE, 30, ITEM_STONE_PICKAXE, 40, &d), 1);
    CHECK_EQ_INT(d.out == ITEM_STONE_PICKAXE && d.count == 70 + most / 8 && d.used == 1 && d.cost == ANVIL_JOIN_COST, 1);
    CHECK_EQ_INT(anvil_deal(ITEM_STONE_PICKAXE, 30, e2, 40, &d) && d.out == e2 && d.cost == ANVIL_JOIN_COST + 2, 1);
    CHECK_EQ_INT(anvil_deal(e2, 30, e2, 40, &d) && d.out == e3 && d.cost == ANVIL_JOIN_COST + 3, 1);
    CHECK_EQ_INT(anvil_deal(e3, 30, e3, 40, &d) && d.out == e3, 1); /* III is the top */
    CHECK_EQ_INT(anvil_deal(e2, 30, u1, 40, &d) && d.out == e2, 1); /* the left one's kept */
    CHECK_EQ_INT(anvil_deal(e2, most, u1, most, &d), 0);             /* nothing new */
    CHECK_EQ_INT(anvil_deal(ITEM_STONE_PICKAXE, 30, ITEM_WOOD_PICKAXE, 40, &d), 0); /* not the same tool */
    CHECK_EQ_INT(anvil_deal(ITEM_STONE_PICKAXE, most - 1, ITEM_STONE_PICKAXE, most, &d) && d.count == most, 1);
}

static void setup(void)
{
    settings_init(&s_set);
    s_rules.mode = GAMEMODE_SURVIVAL;
    s_rules.death = DEATH_NORMAL;
    hotbar_init(&s_hb);
    memset(s_hb.block, 0, sizeof s_hb.block);
    memset(s_hb.count, 0, sizeof s_hb.count);
    bag_init(&s_bag);
    picker_init(&s_picker);
    survival_init(&s_sv, 64.0f);
    craft_init(&s_craft);
    chest_init(&s_c);
    box_init(&s_bs);
    memset(&s_bp, 0, sizeof s_bp);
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
    use_open_chest(&s_c, &s_bs, &s_craft, &s_hb, &s_bag, &s_rules, BLOCK_ANVIL, AX, AY, AZ);
}

static int cx(int cell) { return BAG_X0 + (cell % BAG_COLS) * P + P / 2; }
static int cy(int cell) { return BAG_Y0 + (cell / BAG_COLS) * P + P / 2; }
#define HY (HOTBAR_Y0 + P / 2)
#define BX (ANVIL_UI_X + ANVIL_UI_W / 2)
#define BY (ANVIL_UI_Y + ANVIL_UI_BTN_H / 2)

static void check_screen(void)
{
    Box *b;
    int k, none = 0, most = tool_uses(ITEM_STONE_PICKAXE);
    long lit = 0;

    for (k = 0; k < BAG_SLOTS; k++)
        none += anvil_ui_slot(k) == CHEST_NONE;
    CHECK_EQ_INT(none == BAG_SLOTS - 2 && anvil_ui_slot(ANVIL_UI_LEFT_CELL) == 0 && anvil_ui_slot(ANVIL_UI_RIGHT_CELL) == 1, 1);
    CHECK_EQ_INT(anvil_ui_slot_ok(0, ITEM_STONE_PICKAXE) && anvil_ui_slot_ok(1, BLOCK_COBBLESTONE), 1);
    CHECK_EQ_INT(anvil_ui_slot_ok(0, BLOCK_COBBLESTONE), 0); /* the left slot holds a tool */
    CHECK_EQ_INT(anvil_ui_button_at(BX, BY) && !anvil_ui_button_at(ANVIL_UI_X - 1, BY), 1);
    setup();
    CHECK_EQ_INT(s_c.open && s_c.anvil && !s_c.table && !s_c.barrel && !s_c.oven, 1);
    CHECK_EQ_INT(chest_gone(&s_c, AX, AY, AZ, BLOCK_ANVIL), 0);
    CHECK_EQ_INT(chest_gone(&s_c, AX, AY, AZ, BLOCK_ENCHANT_TABLE), 1);
    s_hb.block[0] = ITEM_STONE_PICKAXE;
    s_hb.count[0] = 10;
    s_hb.block[1] = BLOCK_COBBLESTONE;
    s_hb.count[1] = 20;
    bottom_touch(&s_bp, HOTBAR_X0 + P / 2, HY); /* the pickaxe into the left slot */
    bottom_touch(&s_bp, cx(ANVIL_UI_LEFT_CELL), cy(ANVIL_UI_LEFT_CELL));
    bottom_touch(&s_bp, HOTBAR_X0 + P + P / 2, HY); /* the stone into the right */
    bottom_touch(&s_bp, cx(ANVIL_UI_RIGHT_CELL), cy(ANVIL_UI_RIGHT_CELL));
    b = box_at(&s_bs, AX, AY, AZ);
    CHECK_EQ_INT(b != NULL && b->block[0] == ITEM_STONE_PICKAXE && b->block[1] == BLOCK_COBBLESTONE, 1);
    s_sv.xp_level = 2; /* too few levels: nothing */
    bottom_touch(&s_bp, BX, BY);
    CHECK_EQ_INT(b->count[0] == 10 && b->count[1] == 20 && s_sv.xp_level == 2, 1);
    memset(s_pic, 0, sizeof s_pic);
    bottom_draw_bgr8(s_pic, 320, 240, &s_bp, SAVEUI_NONE, 0);
    for (k = 0; k < (int)sizeof s_pic; k++)
        lit += s_pic[k] != 0;
    CHECK_EQ_INT(lit > 1000, 1);
    s_sv.xp_level = 9;
    bottom_touch(&s_bp, BX, BY);
    CHECK_EQ_INT(b->block[0] == ITEM_STONE_PICKAXE && b->count[0] == most, 1);
    CHECK_EQ_INT(b->count[1] == 16 && s_sv.xp_level == 5, 1);
    b->block[0] = b->block[1] = ench_apply(ITEM_STONE_PICKAXE, ENCH_FORTUNE, 1); /* two the same: joined */
    b->count[0] = b->count[1] = 10;
    s_sv.xp_level = 9;
    bottom_touch(&s_bp, BX, BY);
    CHECK_EQ_INT(b->block[0], ench_apply(ITEM_STONE_PICKAXE, ENCH_FORTUNE, 2));
    CHECK_EQ_INT(b->block[1] == BLOCK_AIR && b->count[1] == 0 && s_sv.xp_level == 9 - ANVIL_JOIN_COST - 2, 1);
    b->block[0] = BLOCK_AIR; /* a block never goes in the left slot */
    b->count[0] = 0;
    s_hb.block[2] = BLOCK_DIRT;
    s_hb.count[2] = 5;
    bottom_touch(&s_bp, HOTBAR_X0 + 2 * P + P / 2, HY);
    bottom_touch(&s_bp, cx(ANVIL_UI_LEFT_CELL), cy(ANVIL_UI_LEFT_CELL));
    CHECK_EQ_INT(b->block[0] == BLOCK_AIR && s_hb.block[2] == BLOCK_DIRT && s_hb.count[2] == 5, 1);
}

void test_anvil(void)
{
    check_block();
    check_deal();
    check_screen();
}
