#include <stdint.h>
#include <string.h>

#include "block.h"
#include "blocktex.h"
#include "box.h"
#include "creature.h"
#include "dropped.h"
#include "enchant.h"
#include "enchant_ui.h"
#include "furnace.h"
#include "item.h"
#include "mine.h"
#include "save.h"
#include "save_boxes.h"
#include "survival.h"
#include "test.h"
#include "tool.h"
#include "use.h"

/* swd- group: the iron pickaxe enchanted as the stone one may be
 * (Efficiency, Unbreaking, Silk Touch), in ids of its own after every other
 * item (item.h's ITEM_IRON_ENCH), still iron in all else; Silk Touch takes
 * diamond ore whole. And a save keeping the new ids, the swords' too. */

static const GameRules k_survival = { GAMEMODE_SURVIVAL, DEATH_NORMAL };

/* Breaking block with tool: the one thing it drops (its count in *n), BLOCK_AIR for nothing, -2 for several. */
static int dropped_one(const GameRules *rules, int block, int tool, int *n)
{
    Dropped d;
    int k, id = BLOCK_AIR;

    dropped_init(&d);
    *n = 0;
    use_broke(&d, rules, 5u, 3, 64, 3, block, BLOCK_AIR, tool);
    for (k = 0; k < DROPPED_MAX; k++)
        if (d.d[k].live) {
            id = id == BLOCK_AIR ? d.d[k].id : -2;
            *n = d.d[k].count;
        }
    return id;
}

#define IRON(kind, level) ench_apply(ITEM_IRON_PICKAXE, kind, level)

static void iron_ids(void)
{
    int id, kind, level, seen = 0, ok = 1, sharp_ok = 1;

    CHECK_EQ_INT(ench_can(ITEM_IRON_PICKAXE), 1);
    CHECK_EQ_INT(enchant_ui_slot_ok(ITEM_IRON_PICKAXE), 1);
    for (kind = ENCH_EFFICIENCY; kind <= ENCH_SILK_TOUCH; kind++) {
        CHECK_EQ_INT(ench_allowed(ITEM_IRON_PICKAXE, kind), ench_allowed(ITEM_STONE_PICKAXE, kind));
        for (level = 0; level <= ENCH_LEVEL_MAX + 1; level++) {
            int want = ench_apply(ITEM_STONE_PICKAXE, kind, level) != BLOCK_AIR;

            id = IRON(kind, level);
            if (!want) {
                sharp_ok &= id == BLOCK_AIR;
                continue;
            }
            seen++;
            ok &= id >= ITEM_IRON_ENCH && id < ITEM_IRON_ENCH_END;
            ok &= ench_kind(id) == kind && ench_level(id) == level && ench_strip(id) == ITEM_IRON_PICKAXE;
            ok &= !ench_can(id) && !enchant_ui_slot_ok(id) && ench_apply(id, ENCH_UNBREAKING, 1) == BLOCK_AIR;
            ok &= tool_is(id) && tool_kind(id) == TOOL_PICKAXE && tool_base(id) == ITEM_IRON_PICKAXE;
            ok &= tool_tier(id) == tool_tier(ITEM_IRON_PICKAXE) && tool_uses(id) == TOOL_IRON_USES;
            ok &= item_count_max(id) == TOOL_IRON_USES && item_tile(id) == TILE_IRON_PICKAXE;
            ok &= !tool_wooden(id) && furnace_fuel_ms(id) == 0 && tool_upgrade(id) == BLOCK_AIR;
            ok &= tool_harvests(BLOCK_DIAMOND_ORE, id) && tool_harvests(BLOCK_GOLD_ORE, id);
            ok &= tool_speed(id) == TOOL_IRON_SPEED + (kind == ENCH_EFFICIENCY ? level * level + 1 : 0);
            ok &= creature_damage(id) == creature_damage(ITEM_IRON_PICKAXE);
            ok &= item_is(id) && item_slot_ok(id);
        }
    }
    CHECK_EQ_INT(ok, 1);
    CHECK_EQ_INT(sharp_ok, 1);
    CHECK_EQ_INT(seen, 2 * ENCH_LEVEL_MAX + 1); /* Efficiency, Unbreaking I..III, Silk Touch */
    CHECK_EQ_INT(IRON(ENCH_SILK_TOUCH, 1), ITEM_IRON_SILK);
    CHECK_EQ_INT(IRON(ENCH_EFFICIENCY, 1), ITEM_IRON_ENCH);
    CHECK_EQ_INT(IRON(ENCH_UNBREAKING, 3), ITEM_IRON_ENCH + 5);
    CHECK_EQ_INT(ench_kind(ITEM_IRON_PICKAXE) == ENCH_NONE && ench_strip(ITEM_IRON_PICKAXE) == ITEM_IRON_PICKAXE, 1);
    CHECK_EQ_INT(ench_strip(ITEM_IRON_ENCH_END) != ITEM_IRON_PICKAXE && ench_kind(ITEM_IRON_ENCH - 1) == ENCH_NONE, 1); /* swd-: the swords' after */
    CHECK_EQ_INT(tool_speed(IRON(ENCH_UNBREAKING, 2)), TOOL_IRON_SPEED);
    CHECK_NEAR(mine_time_with(BLOCK_STONE, IRON(ENCH_UNBREAKING, 2)), mine_time_with(BLOCK_STONE, ITEM_IRON_PICKAXE), 0.0001f);
    CHECK_EQ_INT(mine_time_with(BLOCK_STONE, IRON(ENCH_EFFICIENCY, 2)) < mine_time_with(BLOCK_STONE, ITEM_IRON_PICKAXE), 1);
    /* Unbreaking wears it less; plain iron every time. */
    {
        int k, plain = 0, unb = 0;

        ench_seed(777u);
        for (k = 0; k < 1000; k++) {
            plain += ench_wears(ITEM_IRON_PICKAXE);
            unb += ench_wears(IRON(ENCH_UNBREAKING, 3));
        }
        CHECK_EQ_INT(plain, 1000);
        CHECK_EQ_INT(unb > 150 && unb < 350, 1); /* one in four */
    }
}

static void iron_offers(void)
{
    EnchOffer o[ENCH_OFFERS];
    int x, lvl, k, ok = 1, silk = 0, eff = 0, unb = 0, low = 0;

    for (x = 0; x < 400; x++)
        for (lvl = 0; lvl < 6; lvl++) {
            ok &= ench_offers(ITEM_IRON_PICKAXE, x, 70, -x, lvl, o) == ENCH_OFFERS;
            for (k = 0; k < ENCH_OFFERS; k++) {
                if (o[k].kind == ENCH_SILK_TOUCH) {
                    silk++;
                    low += k != ENCH_OFFERS - 1;
                    ok &= o[k].level == 1 && o[k].cost == ENCH_SILK_COST;
                } else {
                    ok &= o[k].level == k + 1 && o[k].cost == k + 1 && o[k].kind != ENCH_SHARPNESS;
                    ok &= ench_allowed(ITEM_IRON_PICKAXE, o[k].kind);
                }
                eff += o[k].kind == ENCH_EFFICIENCY;
                unb += o[k].kind == ENCH_UNBREAKING;
                ok &= ench_apply(ITEM_IRON_PICKAXE, o[k].kind, o[k].level) != BLOCK_AIR;
            }
        }
    CHECK_EQ_INT(ok, 1);
    CHECK_EQ_INT(low, 0);
    CHECK_EQ_INT(silk > 0 && eff > 0 && unb > 0, 1);
    CHECK_EQ_INT(eff > unb, 1); /* weights 10 and 5 */
    CHECK_EQ_INT(ench_offers(ITEM_IRON_SILK, 0, 0, 0, 9, o), 0);
    CHECK_EQ_INT(ench_offers(IRON(ENCH_EFFICIENCY, 3), 0, 0, 0, 9, o), 0);
}

static void iron_silk(void)
{
    Survival s;
    GameRules r = k_survival;
    int n;

    CHECK_EQ_INT(dropped_one(&k_survival, BLOCK_DIAMOND_ORE, ITEM_IRON_SILK, &n), BLOCK_DIAMOND_ORE);
    CHECK_EQ_INT(n, 1);
    CHECK_EQ_INT(dropped_one(&k_survival, BLOCK_DIAMOND_ORE, ITEM_IRON_PICKAXE, &n), ITEM_DIAMOND);
    CHECK_EQ_INT(dropped_one(&k_survival, BLOCK_DIAMOND_ORE, IRON(ENCH_EFFICIENCY, 2), &n), ITEM_DIAMOND);
    CHECK_EQ_INT(dropped_one(&k_survival, BLOCK_GOLD_ORE, ITEM_IRON_SILK, &n), BLOCK_GOLD_ORE);
    CHECK_EQ_INT(dropped_one(&k_survival, BLOCK_STONE, ITEM_IRON_SILK, &n), BLOCK_STONE);
    CHECK_EQ_INT(dropped_one(&k_survival, BLOCK_STONE, ITEM_IRON_PICKAXE, &n), BLOCK_COBBLESTONE);
    CHECK_EQ_INT(dropped_one(&k_survival, BLOCK_DIAMOND_ORE, ench_apply(ITEM_STONE_PICKAXE, ENCH_SILK_TOUCH, 1), &n),
                 BLOCK_AIR); /* stone cannot take it, Silk Touch or not */
    survival_init(&s, 70.0f);
    CHECK_EQ_INT(use_broke_xp(&s, &r, BLOCK_DIAMOND_ORE, ITEM_IRON_SILK), 0);
    CHECK_EQ_INT(use_broke_xp(&s, &r, BLOCK_DIAMOND_ORE, ITEM_IRON_PICKAXE) > 0, 1);
}

static Boxes s_boxes, s_back;
static uint8_t s_bytes[SAVE_BOXES_MAX];

/* The new ids in the hotbar, the bag and a box come back the same. */
static void saving(void)
{
    SaveInfo in, out;
    static uint8_t buf[SAVE_INFO_SIZE];
    size_t n;
    Box *b;

    memset(&in, 0, sizeof in);
    in.seed = 5u;
    in.y = 70.0f;
    in.daytime = 0.5f;
    weather_init(&in.weather, in.seed);
    in.rules = k_survival;
    in.health = in.food = 20;
    in.hotbar[2] = ITEM_WOOD_SWORD;
    in.hotbar_count[2] = 33;
    in.hotbar[4] = ITEM_IRON_SILK;
    in.hotbar_count[4] = 249;
    in.bag[0] = ITEM_STONE_SWORD;
    in.bag_count[0] = TOOL_STONE_USES;
    in.bag[8] = ITEM_IRON_ENCH_END - 1;
    in.bag_count[8] = 1;
    in.bag[9] = IRON(ENCH_EFFICIENCY, 1);
    in.bag_count[9] = 200;
    save_info_pack(&in, buf);
    memset(&out, 0x5A, sizeof out);
    CHECK_EQ_INT(save_info_unpack(buf, sizeof buf, &out), 1);
    CHECK_EQ_INT(out.hotbar[2] == ITEM_WOOD_SWORD && out.hotbar_count[2] == 33, 1);
    CHECK_EQ_INT(out.hotbar[4] == ITEM_IRON_SILK && out.hotbar_count[4] == 249, 1);
    CHECK_EQ_INT(out.bag[0] == ITEM_STONE_SWORD && out.bag_count[0] == TOOL_STONE_USES, 1);
    CHECK_EQ_INT(out.bag[8] == ITEM_IRON_ENCH_END - 1 && out.bag_count[8] == 1, 1);
    CHECK_EQ_INT(out.bag[9] == ITEM_IRON_ENCH && out.bag_count[9] == 200, 1);

    box_init(&s_boxes);
    box_init(&s_back);
    b = box_get(&s_boxes, 1, 60, 2);
    b->block[4] = ITEM_STONE_SWORD;
    b->count[4] = 100;
    b->block[5] = ITEM_IRON_SILK;
    b->count[5] = 7;
    n = save_boxes_size(&s_boxes);
    CHECK_EQ_INT(save_boxes_pack(&s_boxes, s_bytes) == n, 1);
    CHECK_EQ_INT(save_boxes_unpack(s_bytes, (long)n, &s_back), 1);
    b = box_at(&s_back, 1, 60, 2);
    CHECK_EQ_INT(b != NULL && b->block[4] == ITEM_STONE_SWORD && b->count[4] == 100, 1);
    CHECK_EQ_INT(b != NULL && b->block[5] == ITEM_IRON_SILK && b->count[5] == 7, 1);
}
void test_swd_iron(void)
{
    iron_ids();
    iron_offers();
    iron_silk();
    saving();
}
