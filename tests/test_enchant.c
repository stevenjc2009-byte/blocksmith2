#include "block.h"
#include "creature.h"
#include "enchant.h"
#include "item.h"
#include "test.h"
#include "tool.h"

/* sto-: enchanted tools are ids of their own (enchant.h): every one maps
 * back to its tool, keeps its uses, and adds its enchantment's power. */

static void ids(void)
{
    int v, kind, level, id, e, seen = 0, ok = 1;

    for (v = 0; v < ENCH_VARIANTS; v++)
        for (kind = 1; kind <= ENCH_KINDS_LEVELLED; kind++) /* Silk Touch: test_silk.c */
            for (level = 1; level <= ENCH_LEVEL_MAX; level++) {
                id = tool_from_variant(v);
                e = ench_apply(id, kind, level);
                if (!ench_allowed(id, kind)) {
                    ok &= e == BLOCK_AIR;
                    continue;
                }
                seen++;
                ok &= e >= ITEM_ENCH && e < ITEM_ENCH_END && item_is(e) && item_slot_ok(e);
                ok &= ench_kind(e) == kind && ench_level(e) == level && ench_strip(e) == id;
                ok &= tool_is(e) && tool_kind(e) == tool_kind(id) && tool_uses(e) == tool_uses(id);
                ok &= tool_level(e) == tool_level(id) && tool_variant(e) < 0; /* no second enchanting */
                ok &= item_count_max(e) == item_count_max(id);
                ok &= ench_apply(e, kind, level) == BLOCK_AIR;
            }
    CHECK_EQ_INT(ok, 1);
    CHECK_EQ_INT(seen > 0, 1);
    CHECK_EQ_INT(ench_kind(ITEM_STONE_AXE), ENCH_NONE);
    CHECK_EQ_INT(ench_level(BLOCK_STONE), 0);
    CHECK_EQ_INT(ench_strip(ITEM_STICK), ITEM_STICK);
    CHECK_EQ_INT(ench_apply(ITEM_STICK, ENCH_EFFICIENCY, 1), BLOCK_AIR);
    CHECK_EQ_INT(ench_apply(ITEM_FISHING_ROD, ENCH_UNBREAKING, 1), BLOCK_AIR);
    CHECK_EQ_INT(ench_apply(ITEM_STONE_AXE, ENCH_SHARPNESS, 0), BLOCK_AIR);
    CHECK_EQ_INT(ench_apply(ITEM_STONE_AXE, ENCH_SHARPNESS, ENCH_LEVEL_MAX + 1), BLOCK_AIR);
    /* What each tool may have. */
    CHECK_EQ_INT(ench_allowed(ITEM_WOOD_PICKAXE, ENCH_EFFICIENCY), 1);
    CHECK_EQ_INT(ench_allowed(ITEM_WOOD_PICKAXE, ENCH_SHARPNESS), 0);
    CHECK_EQ_INT(ench_allowed(ITEM_STONE_AXE, ENCH_SHARPNESS), 1);
    CHECK_EQ_INT(ench_allowed(ITEM_WOOD_HOE, ENCH_UNBREAKING), 1);
    CHECK_EQ_INT(ench_allowed(ITEM_WOOD_HOE, ENCH_EFFICIENCY), 0);
    CHECK_EQ_INT(ench_allowed(ITEM_STONE_SHOVEL, ENCH_NONE), 0);
}

static void powers(void)
{
    int eff = ench_apply(ITEM_STONE_AXE, ENCH_EFFICIENCY, 2);
    int sharp = ench_apply(ITEM_STONE_AXE, ENCH_SHARPNESS, 3);
    int unb = ench_apply(ITEM_STONE_AXE, ENCH_UNBREAKING, 3);
    int i, worn = 0;

    CHECK_EQ_INT(tool_speed(eff), tool_speed(ITEM_STONE_AXE) + 5);
    CHECK_EQ_INT(tool_speed(sharp), tool_speed(ITEM_STONE_AXE));
    CHECK_EQ_INT(creature_damage(sharp), creature_damage(ITEM_STONE_AXE) + 2); /* III: +2 (half points: test_sharp.c) */
    CHECK_EQ_INT(creature_damage(eff), creature_damage(ITEM_STONE_AXE));
    CHECK_EQ_INT(ench_speed(ITEM_STONE_AXE) + ench_damage(ITEM_STONE_AXE), 0);
    ench_seed(12345u);
    for (i = 0; i < 4000; i++)
        worn += ench_wears(unb);
    CHECK_EQ_INT(worn > 800 && worn < 1200, 1); /* one in four */
    worn = 0;
    for (i = 0; i < 100; i++)
        worn += ench_wears(eff) + ench_wears(ITEM_STONE_AXE);
    CHECK_EQ_INT(worn, 200);
    CHECK_EQ_INT(ench_name(ENCH_EFFICIENCY)[0] == 'E' && ench_name(ENCH_NONE)[0] == 0, 1);
}

static void offers(void)
{
    EnchOffer o[ENCH_OFFERS], p[ENCH_OFFERS];
    int k, ok = 1, differ = 0, x;

    CHECK_EQ_INT(ench_offers(ITEM_STONE_AXE, 4, 70, -9, 3, o), ENCH_OFFERS);
    for (k = 0; k < ENCH_OFFERS; k++)
        ok &= o[k].level == k + 1 && o[k].cost == k + 1 && ench_allowed(ITEM_STONE_AXE, o[k].kind);
    CHECK_EQ_INT(ok, 1);
    CHECK_EQ_INT(ench_offers(ITEM_STONE_AXE, 4, 70, -9, 3, p), ENCH_OFFERS);
    CHECK_EQ_INT(o[0].kind == p[0].kind && o[1].kind == p[1].kind && o[2].kind == p[2].kind, 1);
    for (x = 0; x < 40; x++) { /* another table, or another level, offers other things */
        ench_offers(ITEM_STONE_AXE, x, 70, -9, 3, p);
        differ += p[0].kind != o[0].kind || p[1].kind != o[1].kind || p[2].kind != o[2].kind;
    }
    CHECK_EQ_INT(differ > 0, 1);
    ench_offers(ITEM_WOOD_HOE, 0, 0, 0, 0, o); /* the hoe: only Unbreaking */
    CHECK_EQ_INT(o[0].kind == ENCH_UNBREAKING && o[2].kind == ENCH_UNBREAKING, 1);
    CHECK_EQ_INT(ench_offers(BLOCK_STONE, 0, 0, 0, 9, o), 0);
    CHECK_EQ_INT(o[0].kind == ENCH_NONE && o[0].cost == 0, 1);
    CHECK_EQ_INT(ench_offers(ITEM_FISHING_ROD, 0, 0, 0, 9, o), 0);
    CHECK_EQ_INT(ench_offers(ench_apply(ITEM_STONE_AXE, ENCH_SHARPNESS, 1), 0, 0, 0, 9, o), 0);
    CHECK_EQ_INT(ench_offers(BLOCK_AIR, 0, 0, 0, 9, o), 0);
}

void test_enchant(void)
{
    ids();
    powers();
    offers();
}
