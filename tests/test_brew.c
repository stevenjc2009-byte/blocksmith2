#include <string.h>

#include "block.h"
#include "blocktex.h"
#include "blocktex_internal.h"
#include "bottom.h"
#include "brew_ui.h"
#include "gpu_shade.h"
#include "item.h"
#include "light.h"
#include "potion.h"
#include "recipe.h"
#include "save_boxes.h"
#include "survive_world.h"
#include "test.h"
#include "test_v040.h"
#include "tool.h"
#include "use.h"

/* PLAY-8: the brewing stand (made, mined, its screen through the bottom
 * screen's taps, brew_ui.h) and the potions (brewed, drunk, worn off,
 * potion.h), night sight in the shader's numbers (gpu_shade.h). */

#define P HOTBAR_PITCH
#define SX 12
#define SY 64
#define SZ -7

static Settings s_set;
static GameRules s_rules;
static Hotbar s_hb;
static Bag s_bag;
static Picker s_picker;
static Survival s_sv;
static Craft s_craft;
static Chest s_c;
static Boxes s_bs, s_back;
static BottomParts s_bp;
static uint32_t s_atlas[BLOCKTEX_TEXELS];
static unsigned char s_pic[320 * 240 * 3];
static uint8_t s_bytes[SAVE_BOXES_MAX];

/* The mean colour of a tile's opaque texels, and how many there are. */
static int mean(int tile, int rgb[3])
{
    int x, y, n = 0;
    long sum[3] = { 0, 0, 0 };

    for (y = 0; y < BLOCKTEX_TILE; y++)
        for (x = 0; x < BLOCKTEX_TILE; x++) {
            uint32_t c = blocktex_spare_texel(tile, x, y);

            if ((c & 0xFFu) == 0)
                continue;
            n++;
            sum[0] += (long)(c >> 24);
            sum[1] += (long)((c >> 16) & 0xFFu);
            sum[2] += (long)((c >> 8) & 0xFFu);
        }
    for (x = 0; x < 3; x++)
        rgb[x] = n ? (int)(sum[x] / n) : 0;
    return n;
}

static void check_block(void)
{
    int grid[CRAFT_CELLS] = { BLOCK_AIR, ITEM_IRON_INGOT, BLOCK_AIR, BLOCK_COBBLESTONE, BLOCK_COBBLESTONE,
                              BLOCK_COBBLESTONE, BLOCK_AIR, BLOCK_AIR, BLOCK_AIR };
    const Recipe *r = recipe_match(grid);
    int c[3], t, solid;

    /* The last block id, so it stays at the top: after opt/build2's 245..253
     * when the two merge (254), and no saved id before it moves. */
    CHECK_EQ_INT(BLOCK_BREWING_STAND == BLOCK_MORE_LAST && BLOCK_BREWING_STAND > BLOCK_ANVIL, 1);
    CHECK_EQ_INT(ITEM_POTION_HEAL == ITEM_SWORD_ENCH3_END && ITEM_POTION_NIGHT < ITEM_END, 1);  /* nor any item's */
    CHECK_EQ_INT(r != NULL && r->out == BLOCK_BREWING_STAND && r->n == 1, 1);
    CHECK_EQ_INT(block_holds(BLOCK_BREWING_STAND) && block_solid(BLOCK_BREWING_STAND), 1);
    CHECK_EQ_INT(tool_wants(BLOCK_BREWING_STAND), TOOL_PICKAXE);
    CHECK_EQ_INT(tool_harvests(BLOCK_BREWING_STAND, ITEM_WOOD_PICKAXE), 1);
    CHECK_EQ_INT(item_drop_of(BLOCK_BREWING_STAND), BLOCK_BREWING_STAND);
    for (t = TILE_BREW_TOP, solid = 1; t <= TILE_BREW_BOTTOM; t++)
        solid &= mean(t, c) == BLOCKTEX_TILE * BLOCKTEX_TILE; /* a block's faces: no holes */
    CHECK_EQ_INT(solid, 1);
    mean(TILE_BREW_SIDE, c);
    CHECK_EQ_INT(c[0] > c[2], 1); /* warm wood and brass, not grey */
    /* the potions: one each, their own icons, each a flask of its colour on clear */
    CHECK_EQ_INT(item_tile(ITEM_POTION_HEAL) == TILE_POTION_HEAL && item_tile(ITEM_POTION_SPEED) == TILE_POTION_SPEED &&
                     item_tile(ITEM_POTION_NIGHT) == TILE_POTION_NIGHT, 1);
    CHECK_EQ_INT(item_count_max(ITEM_POTION_HEAL) == 1 && item_count_max(ITEM_POTION_NIGHT) == 1, 1);
    t = mean(TILE_POTION_HEAL, c);
    CHECK_EQ_INT(t > 60 && t < BLOCKTEX_TILE * BLOCKTEX_TILE, 1);
    CHECK_EQ_INT(c[0] > c[1] + 40 && c[0] > c[2] + 40, 1); /* healing: red */
    mean(TILE_POTION_SPEED, c);
    CHECK_EQ_INT(c[2] > c[0] + 40 && c[1] > c[0], 1);       /* swiftness: sky blue */
    mean(TILE_POTION_NIGHT, c);
    CHECK_EQ_INT(c[2] > c[0] + 40 && c[2] > c[1] + 40, 1);  /* night sight: deep blue */
}

static void check_potions(void)
{
    PotionFx fx;
    int k, others = 0;

    CHECK_EQ_INT(potion_brew(ITEM_MELON_SLICE), ITEM_POTION_HEAL);
    CHECK_EQ_INT(potion_brew(BLOCK_SUGAR_CANE), ITEM_POTION_SPEED);
    CHECK_EQ_INT(potion_brew(ITEM_CARROT), ITEM_POTION_NIGHT);
    for (k = 0; k < ITEM_END; k++)
        others += potion_brew(k) != BLOCK_AIR;
    CHECK_EQ_INT(others, 3); /* nothing else brews */
    CHECK_EQ_INT(potion_is(ITEM_POTION_SPEED) && !potion_is(ITEM_WATER_BOTTLE) && !potion_is(BLOCK_AIR), 1);

    s_rules.mode = GAMEMODE_SURVIVAL;
    potion_clear(&fx);
    survival_init(&s_sv, 64.0f);
    memset(s_hb.block, 0, sizeof s_hb.block);
    memset(s_hb.count, 0, sizeof s_hb.count);
    s_hb.chosen = 2;
    s_hb.block[2] = BLOCK_DIRT;
    s_hb.count[2] = 4;
    CHECK_EQ_INT(potion_drink(&fx, &s_sv, &s_hb, &s_rules), 0); /* not a potion: left to the rest */
    CHECK_EQ_INT(s_hb.block[2] == BLOCK_DIRT && s_hb.count[2] == 4, 1);
    /* healing: eight halves back, never past full, the glass left */
    s_sv.health = 6;
    s_hb.block[2] = ITEM_POTION_HEAL;
    s_hb.count[2] = 1;
    CHECK_EQ_INT(potion_drink(&fx, &s_sv, &s_hb, &s_rules), 1);
    CHECK_EQ_INT(s_sv.health, 6 + POTION_HEAL_HALF);
    CHECK_EQ_INT(s_hb.block[2] == ITEM_GLASS_BOTTLE && s_hb.count[2] == 1, 1);
    s_sv.health = SURVIVAL_MAX - 2;
    s_hb.block[2] = ITEM_POTION_HEAL;
    potion_drink(&fx, &s_sv, &s_hb, &s_rules);
    CHECK_EQ_INT(s_sv.health, SURVIVAL_MAX);
    CHECK_EQ_INT(fx.speed == 0.0f && fx.night == 0.0f, 1); /* healing starts nothing */
    /* swiftness: faster, for its time, then not */
    CHECK_NEAR(potion_speed(&fx), 1.0f, 1e-6);
    s_hb.block[2] = ITEM_POTION_SPEED;
    potion_drink(&fx, &s_sv, &s_hb, &s_rules);
    CHECK_EQ_INT(potion_speed(&fx) > 1.0f, 1);
    CHECK_NEAR(potion_speed(&fx), POTION_SPEED_X, 1e-6);
    potion_step(&fx, POTION_SECONDS - 1.0f);
    CHECK_EQ_INT(potion_speed(&fx) > 1.0f, 1);
    potion_step(&fx, 1.5f);
    CHECK_NEAR(potion_speed(&fx), 1.0f, 1e-6);
    /* night sight: full, then fading over its last seconds, then gone */
    CHECK_NEAR(potion_night(&fx), 0.0f, 1e-6);
    s_hb.block[2] = ITEM_POTION_NIGHT;
    potion_drink(&fx, &s_sv, &s_hb, &s_rules);
    CHECK_NEAR(potion_night(&fx), 1.0f, 1e-6);
    potion_step(&fx, POTION_SECONDS - POTION_NIGHT_FADE_S * 0.5f);
    CHECK_NEAR(potion_night(&fx), 0.5f, 1e-4);
    potion_step(&fx, POTION_NIGHT_FADE_S * 0.25f);
    CHECK_NEAR(potion_night(&fx), 0.25f, 1e-4); /* still going down */
    potion_step(&fx, POTION_NIGHT_FADE_S);
    CHECK_NEAR(potion_night(&fx), 0.0f, 1e-6);
    /* creative: it works and stays in the hand */
    s_rules.mode = GAMEMODE_CREATIVE;
    s_hb.block[2] = ITEM_POTION_SPEED;
    CHECK_EQ_INT(potion_drink(&fx, &s_sv, &s_hb, &s_rules), 1);
    CHECK_EQ_INT(s_hb.block[2] == ITEM_POTION_SPEED && s_hb.count[2] == 1 && potion_speed(&fx) > 1.0f, 1);
    potion_clear(&fx);
    CHECK_EQ_INT(potion_speed(&fx) == 1.0f && potion_night(&fx) == 0.0f, 1);
    potion_live()->speed = potion_live()->night = 50.0f; /* a death ends the game's own */
    use_respawn(&s_hb, &s_bag, &s_sv, &s_rules, 64.0f);
    CHECK_EQ_INT(potion_speed(potion_live()) == 1.0f && potion_night(potion_live()) == 0.0f, 1);
    potion_live()->speed = potion_live()->night = 50.0f; /* and so does a world loaded */
    survive_world_reset();
    CHECK_EQ_INT(potion_speed(potion_live()) == 1.0f && potion_night(potion_live()) == 0.0f, 1);
    s_rules.mode = GAMEMODE_SURVIVAL;
}

/* Night sight raises the floor light the shader is given, and only that. */
static void check_night(void)
{
    Shade s = { .dip = 0.0f }; /* zeroed */
    ShadeMesh m;
    ShadeUni none, half, full, deep;
    Mat4 id = { { { 1, 0, 0, 0 }, { 0, 1, 0, 0 }, { 0, 0, 1, 0 }, { 0, 0, 0, 1 } } };
    int k;

    shade_light(&s, 0.2f, 0.2f, 0.3f);
    shade_fog(&s, 0.0f, 0.0f, 0.0f, 10.0f, 50.0f, false);
    shade_mesh_plain(&m);
    shade_uniforms(&s, &m, &id, &none);
    shade_night(&s, 0.5f);
    shade_uniforms(&s, &m, &id, &half);
    shade_night(&s, 1.0f);
    shade_uniforms(&s, &m, &id, &full);
    shade_look(&s, 0.0f, 1.0f);
    shade_uniforms(&s, &m, &id, &deep);
    for (k = 0; k < 3; k++) {
        CHECK_NEAR(none.cavek[k], LIGHT_CAVE, 1e-7); /* none: as it was */
        CHECK_EQ_INT(half.cavek[k] > none.cavek[k] && full.cavek[k] > half.cavek[k], 1); /* up, the more the more */
        CHECK_NEAR(full.cavek[k], POTION_NIGHT_FLOOR, 1e-6);
        CHECK_NEAR(deep.cavek[k], POTION_NIGHT_FLOOR, 1e-6); /* deep down too */
        CHECK_NEAR(full.lightk[k], none.lightk[k], 1e-9); /* the sky and torches as they were */
        CHECK_NEAR(full.warmk[k], none.warmk[k], 1e-9);
    }
    shade_night(&s, 7.0f);
    CHECK_NEAR(s.night, 1.0f, 1e-9);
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
    use_open_chest(&s_c, &s_bs, &s_craft, &s_hb, &s_bag, &s_rules, BLOCK_BREWING_STAND, SX, SY, SZ);
}

static int cx(int cell) { return BAG_X0 + (cell % BAG_COLS) * P + P / 2; }
static int cy(int cell) { return BAG_Y0 + (cell / BAG_COLS) * P + P / 2; }
#define HY (HOTBAR_Y0 + P / 2)
#define HX(k) (HOTBAR_X0 + (k) * P + P / 2)
#define BX (BREW_UI_X + BREW_UI_W / 2)
#define BY (BREW_UI_Y + BREW_UI_BTN_H / 2)

/* Hotbar slot k into the stand's panel cell. */
static void put(int k, int cell)
{
    bottom_touch(&s_bp, HX(k), HY);
    bottom_touch(&s_bp, cx(cell), cy(cell));
}

static void check_screen(void)
{
    Box *b;
    int k, none = 0;
    long lit = 0;
    size_t n;

    for (k = 0; k < BAG_SLOTS; k++)
        none += brew_ui_slot(k) == CHEST_NONE;
    CHECK_EQ_INT(none == BAG_SLOTS - BREW_UI_SLOTS && brew_ui_slot(BREW_UI_INGREDIENT_CELL) == 0, 1);
    CHECK_EQ_INT(brew_ui_slot(BREW_UI_BOTTLE_CELL) == 1 && brew_ui_slot(BREW_UI_BOTTLE_CELL + 2) == 3, 1);
    CHECK_EQ_INT(brew_ui_slot_ok(0, ITEM_CARROT) && brew_ui_slot_ok(1, ITEM_WATER_BOTTLE) && brew_ui_slot_ok(3, ITEM_POTION_HEAL), 1);
    CHECK_EQ_INT(brew_ui_slot_ok(0, BLOCK_DIRT) || brew_ui_slot_ok(2, BLOCK_DIRT) || brew_ui_slot_ok(0, ITEM_WATER_BOTTLE), 0);
    CHECK_EQ_INT(brew_ui_button_at(BX, BY) && !brew_ui_button_at(BREW_UI_X - 1, BY), 1);
    setup();
    CHECK_EQ_INT(s_c.open && s_c.brew && !s_c.anvil && !s_c.table && !s_c.barrel && !s_c.oven, 1);
    CHECK_EQ_INT(chest_gone(&s_c, SX, SY, SZ, BLOCK_BREWING_STAND), 0);
    CHECK_EQ_INT(chest_gone(&s_c, SX, SY, SZ, BLOCK_ANVIL), 1);
    s_hb.block[0] = ITEM_MELON_SLICE;
    s_hb.count[0] = 3;
    s_hb.block[1] = ITEM_WATER_BOTTLE;
    s_hb.count[1] = 1;
    s_hb.block[2] = ITEM_WATER_BOTTLE;
    s_hb.count[2] = 1;
    s_hb.block[3] = BLOCK_DIRT;
    s_hb.count[3] = 5;
    put(3, BREW_UI_INGREDIENT_CELL); /* dirt never goes in */
    CHECK_EQ_INT(s_hb.block[3] == BLOCK_DIRT && s_hb.count[3] == 5, 1);
    put(1, BREW_UI_BOTTLE_CELL); /* a bottle of water: no ingredient yet, so nothing brews */
    b = box_at(&s_bs, SX, SY, SZ);
    CHECK_EQ_INT(b != NULL && b->block[1] == ITEM_WATER_BOTTLE, 1);
    bottom_touch(&s_bp, BX, BY);
    CHECK_EQ_INT(b->block[1], ITEM_WATER_BOTTLE);
    put(0, BREW_UI_INGREDIENT_CELL);
    put(2, BREW_UI_BOTTLE_CELL + 2);
    CHECK_EQ_INT(b->block[0] == ITEM_MELON_SLICE && b->count[0] == 3 && b->block[3] == ITEM_WATER_BOTTLE, 1);
    CHECK_EQ_INT(brew_ui_makes(b), ITEM_POTION_HEAL);
    memset(s_pic, 0, sizeof s_pic);
    bottom_draw_bgr8(s_pic, 320, 240, &s_bp, SAVEUI_NONE, 0);
    for (k = 0; k < (int)sizeof s_pic; k++)
        lit += s_pic[k] != 0;
    CHECK_EQ_INT(lit > 1000, 1);
    bottom_touch(&s_bp, BX, BY); /* brewed: both bottles, one slice used */
    CHECK_EQ_INT(b->block[1] == ITEM_POTION_HEAL && b->block[3] == ITEM_POTION_HEAL && b->block[2] == BLOCK_AIR, 1);
    CHECK_EQ_INT(b->count[0], 2);
    bottom_touch(&s_bp, BX, BY); /* nothing left to brew: nothing used */
    CHECK_EQ_INT(b->count[0] == 2 && b->block[1] == ITEM_POTION_HEAL, 1);
    b->count[0] = 1; /* the last of it goes, and the slot is empty */
    b->block[2] = ITEM_WATER_BOTTLE;
    b->count[2] = 1;
    bottom_touch(&s_bp, BX, BY);
    CHECK_EQ_INT(b->block[2] == ITEM_POTION_HEAL && b->block[0] == BLOCK_AIR && b->count[0] == 0, 1);
    /* what is in it is saved as any box's is */
    box_init(&s_back);
    n = save_boxes_size(&s_bs);
    CHECK_EQ_INT(save_boxes_pack(&s_bs, s_bytes) == n, 1);
    CHECK_EQ_INT(save_boxes_unpack(s_bytes, (long)n, &s_back), 1);
    b = box_at(&s_back, SX, SY, SZ);
    CHECK_EQ_INT(b != NULL && b->block[1] == ITEM_POTION_HEAL && b->block[2] == ITEM_POTION_HEAL && b->count[3] == 1, 1);
}

void test_brew(void)
{
    check_block();
    check_potions();
    check_night();
    check_screen();
}
