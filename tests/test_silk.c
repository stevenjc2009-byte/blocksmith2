#include <stdint.h>
#include <string.h>

#include "bag.h"
#include "block.h"
#include "box.h"
#include "dropped.h"
#include "enchant.h"
#include "fish.h"
#include "item.h"
#include "save.h"
#include "save_boxes.h"
#include "shape.h"
#include "silk.h"
#include "survival.h"
#include "test.h"
#include "tool.h"
#include "use.h"
#include "xp.h"

/* Silk Touch (silk.h, enchant.h): its ids, its offers, what it makes a
 * block drop, the experience it takes from an ore, and a save keeping it. */

static const GameRules k_survival = { GAMEMODE_SURVIVAL, DEATH_NORMAL };
static const GameRules k_creative = { GAMEMODE_CREATIVE, DEATH_NORMAL };

static int silk_of(int tool)
{
    return ench_apply(tool, ENCH_SILK_TOUCH, 1);
}

#define SPICK silk_of(ITEM_STONE_PICKAXE)
#define SSHOVEL silk_of(ITEM_WOOD_SHOVEL)
#define SAXE silk_of(ITEM_STONE_AXE)

/* Breaking block with tool: the one thing it drops, BLOCK_AIR for nothing,
 * -2 for several. */
static int dropped_one(int block, int tool)
{
    Dropped d;
    int k, id = BLOCK_AIR;

    dropped_init(&d);
    use_broke(&d, &k_survival, 5u, 3, 64, 3, block, BLOCK_AIR, tool);
    for (k = 0; k < DROPPED_MAX; k++)
        if (d.d[k].live)
            id = id == BLOCK_AIR ? d.d[k].id : -2;
    return id;
}

static void ids(void)
{
    int v, ok = 1, seen = 0, e, id;
    char label[32];

    for (v = 0; v < ENCH_VARIANTS; v++) {
        id = tool_from_variant(v);
        e = silk_of(id);
        if (tool_kind(id) == TOOL_HOE) {
            ok &= e == BLOCK_AIR && !ench_allowed(id, ENCH_SILK_TOUCH);
            continue;
        }
        seen++;
        ok &= e == ITEM_SILK + v && item_is(e) && item_slot_ok(e);
        ok &= ench_kind(e) == ENCH_SILK_TOUCH && ench_level(e) == 1 && ench_strip(e) == id;
        ok &= tool_is(e) && tool_kind(e) == tool_kind(id) && tool_uses(e) == tool_uses(id);
        ok &= tool_level(e) == tool_level(id) && tool_variant(e) < 0; /* no second enchanting */
        ok &= item_count_max(e) == item_count_max(id) && ench_speed(e) == 0 && ench_damage(e) == 0;
        ok &= ench_wears(e) && ench_apply(e, ENCH_UNBREAKING, 1) == BLOCK_AIR;
        ok &= ench_apply(id, ENCH_SILK_TOUCH, 2) == BLOCK_AIR && ench_apply(id, ENCH_SILK_TOUCH, 0) == BLOCK_AIR;
    }
    CHECK_EQ_INT(ok, 1);
    CHECK_EQ_INT(seen, 18); /* pickaxes, shovels and axes: plain, upgraded once, twice */
    CHECK_EQ_INT(silk_of(ITEM_FISHING_ROD), BLOCK_AIR);
    CHECK_EQ_INT(silk_of(ITEM_STICK), BLOCK_AIR);
    CHECK_EQ_INT(ench_kind(ITEM_SILK - 1) == ENCH_SILK_TOUCH || ench_kind(ITEM_SILK_END) == ENCH_SILK_TOUCH, 0);
    /* No saved id moves: every item before it keeps its id, the old enchantments theirs. */
    CHECK_EQ_INT(ITEM_SILK, ITEM_LAVA_BUCKET + 1);
    CHECK_EQ_INT(ITEM_ENCH_END - ITEM_ENCH, 3 * 3 * 3 * ITEM_TOOL_BASES);
    CHECK_EQ_INT(ench_apply(ITEM_STONE_AXE, ENCH_EFFICIENCY, 2), ITEM_ENCH + (0 * 3 + 1) * ENCH_VARIANTS + 4);
    CHECK_EQ_INT(ench_apply(ITEM_STONE_AXE, ENCH_SHARPNESS, 3), ITEM_ENCH + (2 * 3 + 2) * ENCH_VARIANTS + 4);
    CHECK_EQ_INT(ITEM_COAL, ITEM_ENCH_END);
    CHECK_EQ_INT(ench_has_levels(ENCH_SILK_TOUCH), 0);
    CHECK_EQ_INT(ench_has_levels(ENCH_EFFICIENCY) && ench_has_levels(ENCH_SHARPNESS), 1);
    CHECK_EQ_INT(strcmp(ench_name(ENCH_SILK_TOUCH), "SILK TOUCH"), 0);
    ench_label(ENCH_SILK_TOUCH, 1, label, sizeof label);
    CHECK_EQ_INT(strcmp(label, "SILK TOUCH"), 0); /* no numeral, as Minecraft's */
    ench_label(ENCH_SHARPNESS, 3, label, sizeof label);
    CHECK_EQ_INT(strcmp(label, "SHARPNESS III"), 0);
    ench_label(ENCH_EFFICIENCY, 1, label, sizeof label);
    CHECK_EQ_INT(strcmp(label, "EFFICIENCY I"), 0);
}

/* Where Silk Touch may be offered: a pickaxe, shovel or axe, the top offer only, rarely. */
static void offers(void)
{
    static const int k_tools[4] = { ITEM_STONE_PICKAXE, ITEM_WOOD_SHOVEL, ITEM_STONE_AXE, ITEM_WOOD_HOE };
    EnchOffer o[ENCH_OFFERS];
    int t, x, lvl, k, silk[4] = { 0, 0, 0, 0 }, top = 0, low = 0, other_ok = 1, total = 0;

    for (t = 0; t < 4; t++)
        for (x = 0; x < 400; x++)
            for (lvl = 0; lvl < 6; lvl++) {
                ench_offers(k_tools[t], x, 70, -x, lvl, o);
                total += t == 0;
                for (k = 0; k < ENCH_OFFERS; k++) {
                    if (o[k].kind == ENCH_SILK_TOUCH) {
                        silk[t]++;
                        top += k == ENCH_OFFERS - 1;
                        low += k != ENCH_OFFERS - 1;
                        other_ok &= o[k].level == 1 && o[k].cost == ENCH_SILK_COST;
                    } else {
                        other_ok &= o[k].level == k + 1 && o[k].cost == k + 1 && ench_allowed(k_tools[t], o[k].kind);
                    }
                }
            }
    CHECK_EQ_INT(other_ok, 1);
    CHECK_EQ_INT(low, 0); /* only the top offer */
    CHECK_EQ_INT(silk[0] > 0 && silk[1] > 0 && silk[2] > 0, 1); /* pickaxe, shovel, axe */
    CHECK_EQ_INT(silk[3], 0);                                   /* never a hoe */
    CHECK_EQ_INT(top, silk[0] + silk[1] + silk[2]);
    CHECK_EQ_INT(silk[0] * 100 / total < 40 && silk[0] * 100 / total > 3, 1); /* rare, not never */
    CHECK_EQ_INT(silk[2] < silk[0], 1); /* the axe has more to choose from */
    for (x = 0; x < 400; x++) { /* the table's own call makes the Silk Touch tool */
        ench_offers(ITEM_STONE_PICKAXE, x, 70, 0, 9, o);
        if (o[2].kind == ENCH_SILK_TOUCH) {
            CHECK_EQ_INT(ench_apply(ITEM_STONE_PICKAXE, o[2].kind, o[2].level),
                         ITEM_SILK + tool_variant(ITEM_STONE_PICKAXE));
            break;
        }
    }
    CHECK_EQ_INT(x < 400, 1);
    CHECK_EQ_INT(ench_offers(SPICK, 0, 0, 0, 9, o), 0); /* enchanted already */
}

/* The sea's tools never have it. */
static void fishing(void)
{
    int pick, count, bad = 0;

    for (pick = 0; pick < 600; pick++)
        bad += ench_kind(fish_catch(97, (uint32_t)pick, &count)) == ENCH_SILK_TOUCH;
    CHECK_EQ_INT(bad, 0);
}

static void drops(void)
{
    static const int k_leaves[6] = { BLOCK_OAK_LEAVES, BLOCK_BIRCH_LEAVES, BLOCK_SPRUCE_LEAVES,
                                     BLOCK_DARK_OAK_LEAVES, BLOCK_JUNGLE_LEAVES, BLOCK_ACACIA_LEAVES };
    /* Whole with Silk Touch, and what each gives without: a pickaxe is the tool that takes them all. */
    static const int k_whole[][2] = { { BLOCK_ICE, BLOCK_AIR }, { BLOCK_GLASS, BLOCK_AIR },
                                      { BLOCK_GLASS_PANE, BLOCK_AIR }, { BLOCK_GRASS, BLOCK_DIRT },
                                      /* fix2-: snowy grass moved to test_fix2.c, it drops plain grass */
                                      { BLOCK_STONE, BLOCK_COBBLESTONE },
                                      { BLOCK_COAL_ORE, ITEM_COAL } };
    int i, ok = 1;

    for (i = 0; i < (int)(sizeof k_whole / sizeof *k_whole); i++) {
        int b = k_whole[i][0];

        ok &= silk_drop_of(b) == b && silk_works(b, SPICK);
        ok &= dropped_one(b, SPICK) == b;                              /* silk pickaxe: itself */
        ok &= dropped_one(b, ITEM_STONE_PICKAXE) == k_whole[i][1];     /* the same pickaxe without: as before */
        ok &= dropped_one(b, ench_apply(ITEM_STONE_PICKAXE, ENCH_EFFICIENCY, 2)) == k_whole[i][1];
        ok &= dropped_one(b, ench_apply(ITEM_STONE_PICKAXE, ENCH_UNBREAKING, 1)) == k_whole[i][1];
        if (!tool_needed(b)) { /* a shovel or an axe with it takes what needs no pickaxe */
            ok &= dropped_one(b, SSHOVEL) == b && dropped_one(b, SAXE) == b;
        } else {              /* stone and ore: tool_harvests() still decides */
            ok &= dropped_one(b, SSHOVEL) == BLOCK_AIR && dropped_one(b, SAXE) == BLOCK_AIR;
        }
    }
    CHECK_EQ_INT(ok, 1);
    for (i = 0; i < 6; i++) {
        CHECK_EQ_INT(silk_drop_of(k_leaves[i]), k_leaves[i]);
        CHECK_EQ_INT(dropped_one(k_leaves[i], SAXE), k_leaves[i]);
        CHECK_EQ_INT(dropped_one(k_leaves[i], SPICK), k_leaves[i]);
        CHECK_EQ_INT(dropped_one(k_leaves[i], SSHOVEL), k_leaves[i]);
        CHECK_EQ_INT(dropped_one(k_leaves[i], ITEM_STONE_AXE), BLOCK_AIR); /* without it: nothing */
    }
    /* Diamond ore: a plain iron pickaxe gives a diamond (swd-: a Silk Touch one the ore, test_swd.c), a
     * stone one cannot take it. */
    CHECK_EQ_INT(dropped_one(BLOCK_DIAMOND_ORE, ITEM_IRON_PICKAXE), ITEM_DIAMOND);
    CHECK_EQ_INT(dropped_one(BLOCK_DIAMOND_ORE, SPICK), BLOCK_AIR);
    CHECK_EQ_INT(silk_drop_of(BLOCK_DIAMOND_ORE), BLOCK_DIAMOND_ORE);
    /* What drops nothing even with it in Minecraft, and what it leaves alone. */
    CHECK_EQ_INT(dropped_one(BLOCK_FERN, SAXE), BLOCK_AIR);
    CHECK_EQ_INT(dropped_one(BLOCK_DEAD_BUSH, SSHOVEL), BLOCK_AIR);
    CHECK_EQ_INT(dropped_one(BLOCK_LAVA, SPICK), BLOCK_AIR);
    CHECK_EQ_INT(dropped_one(BLOCK_WATER, SPICK), BLOCK_AIR);
    CHECK_EQ_INT(dropped_one(BLOCK_AIR, SPICK), BLOCK_AIR);
    CHECK_EQ_INT(dropped_one(BLOCK_FARMLAND, SSHOVEL), BLOCK_DIRT);
    CHECK_EQ_INT(dropped_one(BLOCK_WHEAT, SSHOVEL), ITEM_SEEDS);
    CHECK_EQ_INT(dropped_one(BLOCK_WHEAT_RIPE, SAXE), dropped_one(BLOCK_WHEAT_RIPE, ITEM_STONE_AXE)); /* wheat and seeds, as ever */
    CHECK_EQ_INT(silk_drop_of(BLOCK_SHORT_GRASS) == BLOCK_AIR && silk_drop_of(BLOCK_FERN) == BLOCK_AIR, 1);
    CHECK_EQ_INT(silk_drop_of(BLOCK_FARMLAND) == BLOCK_AIR && silk_drop_of(BLOCK_WHEAT) == BLOCK_AIR, 1);
    /* Blocks that already drop themselves still do (packed ice, iron and gold ore, bookshelf, clay). */
    CHECK_EQ_INT(dropped_one(BLOCK_PACKED_ICE, SPICK), BLOCK_PACKED_ICE);
    CHECK_EQ_INT(dropped_one(BLOCK_IRON_ORE, SPICK), BLOCK_IRON_ORE);
    CHECK_EQ_INT(dropped_one(BLOCK_BOOKSHELF, SAXE), BLOCK_BOOKSHELF);
    CHECK_EQ_INT(dropped_one(BLOCK_CLAY, SSHOVEL), BLOCK_CLAY);
    CHECK_EQ_INT(dropped_one(BLOCK_COBBLESTONE, SPICK), BLOCK_COBBLESTONE);
    CHECK_EQ_INT(dropped_one(BLOCK_DIRT, SSHOVEL), BLOCK_DIRT);
    /* Only a Silk Touch tool: a hand and every other enchantment get the normal drop. */
    CHECK_EQ_INT(silk_works(BLOCK_ICE, BLOCK_AIR) || silk_works(BLOCK_ICE, ITEM_STONE_PICKAXE), 0);
    CHECK_EQ_INT(silk_works(BLOCK_DIRT, SPICK) || silk_works(BLOCK_COBBLESTONE, SPICK), 0);
    /* Creative: nothing drops at all. */
    {
        Dropped d;

        dropped_init(&d);
        CHECK_EQ_INT(use_broke(&d, &k_creative, 5u, 0, 64, 0, BLOCK_ICE, BLOCK_AIR, SPICK), 0);
    }
    /* A double slab of stone is still two stone slabs, not two stone. */
    {
        Dropped d;
        int k, n = 0, slabs = 0;

        dropped_init(&d);
        use_broke_cell(&d, &k_survival, 5u, 0, 64, 0, BLOCK_STONE, SHAPE_DOUBLE, BLOCK_AIR, SPICK);
        for (k = 0; k < DROPPED_MAX; k++)
            if (d.d[k].live) {
                n++;
                slabs += d.d[k].id == BLOCK_STONE_SLAB ? d.d[k].count : 0;
            }
        CHECK_EQ_INT(n == 1 && slabs == 2, 1);
    }
}

/* A leaf taken whole gives no apple and no sapling; with another axe some leaf does. */
static void leaves(void)
{
    Dropped d;
    int x, k, silk_extra = 0, plain_extra = 0, silk_leaf = 0;

    for (x = 0; x < 3000; x++) {
        dropped_init(&d);
        use_broke(&d, &k_survival, 5u, x, 64, 0, BLOCK_OAK_LEAVES, BLOCK_AIR, SAXE);
        for (k = 0; k < DROPPED_MAX; k++)
            if (d.d[k].live)
                d.d[k].id == BLOCK_OAK_LEAVES ? silk_leaf++ : silk_extra++;
        dropped_init(&d);
        use_broke(&d, &k_survival, 5u, x, 64, 0, BLOCK_OAK_LEAVES, BLOCK_AIR, ITEM_STONE_AXE);
        plain_extra += dropped_live(&d);
    }
    CHECK_EQ_INT(silk_leaf, 3000);
    CHECK_EQ_INT(silk_extra, 0);
    CHECK_EQ_INT(plain_extra > 0, 1); /* the check could see an apple or sapling at all */
}

/* No experience from an ore with it; any other tool still gives it. */
static void experience(void)
{
    Survival s;
    GameRules r = k_survival;

    survival_init(&s, 70.0f);
    CHECK_EQ_INT(use_broke_xp(&s, &r, BLOCK_COAL_ORE, SPICK), 0);
    CHECK_EQ_INT(use_broke_xp(&s, &r, BLOCK_IRON_ORE, SPICK), 0);
    CHECK_EQ_INT(s.xp_level == 0 && s.xp_points == 0, 1);
    CHECK_EQ_INT(use_broke_xp(&s, &r, BLOCK_COAL_ORE, ITEM_STONE_PICKAXE), 1);
    CHECK_EQ_INT(use_broke_xp(&s, &r, BLOCK_COAL_ORE, ench_apply(ITEM_STONE_PICKAXE, ENCH_EFFICIENCY, 1)), 1);
    CHECK_EQ_INT(s.xp_points, 2);
}

static Boxes s_boxes, s_back;
static uint8_t s_bytes[SAVE_BOXES_MAX];

/* A Silk Touch tool in the hotbar, the bag and a box comes back the same. */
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
    in.hotbar[3] = SPICK;
    in.hotbar_count[3] = 77;
    in.bag[5] = silk_of(tool_upgrade(tool_upgrade(ITEM_WOOD_AXE)));
    in.bag_count[5] = 40;
    in.bag[9] = ITEM_SILK_END - 1;
    in.bag_count[9] = 1;
    save_info_pack(&in, buf);
    memset(&out, 0x5A, sizeof out);
    CHECK_EQ_INT(save_info_unpack(buf, sizeof buf, &out), 1);
    CHECK_EQ_INT(out.hotbar[3] == SPICK && out.hotbar_count[3] == 77, 1);
    CHECK_EQ_INT(out.bag[5] == in.bag[5] && out.bag_count[5] == 40 && ench_kind(out.bag[5]) == ENCH_SILK_TOUCH, 1);
    CHECK_EQ_INT(out.bag[9] == ITEM_SILK_END - 1 && ench_kind(out.bag[9]) == ENCH_SILK_TOUCH, 1);
    CHECK_EQ_INT(ench_strip(out.hotbar[3]), ITEM_STONE_PICKAXE);

    box_init(&s_boxes);
    box_init(&s_back);
    b = box_get(&s_boxes, 1, 60, 2);
    b->block[4] = SSHOVEL;
    b->count[4] = 30;
    n = save_boxes_size(&s_boxes);
    CHECK_EQ_INT(save_boxes_pack(&s_boxes, s_bytes) == n, 1);
    CHECK_EQ_INT(save_boxes_unpack(s_bytes, (long)n, &s_back), 1);
    b = box_at(&s_back, 1, 60, 2);
    CHECK_EQ_INT(b != NULL && b->block[4] == SSHOVEL && b->count[4] == 30, 1);
}

void test_silk(void)
{
    ids();
    offers();
    fishing();
    drops();
    leaves();
    experience();
    saving();
}
