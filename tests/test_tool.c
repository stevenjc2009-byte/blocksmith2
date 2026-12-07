#include <stdint.h>
#include <string.h>

#include "bag.h"
#include "block.h"
#include "bucket.h"
#include "dropped.h"
#include "hotbar.h"
#include "item.h"
#include "more_blk.h"
#include "build_blk.h"
#include "save.h"
#include "test.h"
#include "tool.h"
#include "use.h"

/* Row 5-08: tools mine faster and wear out (tool.h). Their table, what a
 * block drops by hand and with a pickaxe, a use worn off each block mined,
 * and a tool never stacking: given, dropped, picked up, swapped in the bag
 * and saved with its uses left. Crafting them, their icons and the wear bar
 * are in test_tool_craft.c. */

static const GameRules k_survival = { GAMEMODE_SURVIVAL, DEATH_NORMAL };
static const GameRules k_creative = { GAMEMODE_CREATIVE, DEATH_NORMAL };

#define HAND BLOCK_AIR

static void test_table(void)
{
    int id, b, wants[4] = { 0, 0, 0, 0 }, needed = 0;

    for (id = -1; id <= ITEM_END; id++) { /* overnight 11-30: ids, the items from 256 */
        int iron = id == ITEM_IRON_PICKAXE; /* cav- group */
        int is = (id >= ITEM_WOOD_PICKAXE && id <= ITEM_STONE_SHOVEL) || id == ITEM_WOOD_HOE ||
                 id == ITEM_STONE_HOE || iron || id == ITEM_WOOD_SWORD || id == ITEM_STONE_SWORD; /* row 6-03: the hoes; swd-: the swords */
        int stone = (id >= ITEM_STONE_PICKAXE && id <= ITEM_STONE_SHOVEL) || id == ITEM_STONE_HOE ||
                    id == ITEM_STONE_SWORD;

        if ((id >= ITEM_TOOL_UP1 && id < ITEM_ENCH_END) || (id >= ITEM_SILK && id < ITEM_SILK_END) ||
            (id >= ITEM_IRON_ENCH && id < ITEM_IRON_ENCH_END) || (id >= ITEM_SWORD_ENCH && id < ITEM_SWORD_ENCH_END) ||
            (id >= ITEM_IRON_SWORD && id < ITEM_END)) /* 9-08: the new swords */
            continue; /* row 6-07's upgrades: test_upgrade.c; sto-'s rod to enchanted tools; swd-: test_swd*.c */

        CHECK_EQ_INT(tool_is(id), is);
        CHECK_EQ_INT(tool_uses(id), !is ? 0 : iron ? 250 : stone ? 131 : 59);
        CHECK_EQ_INT(tool_speed(id), !is ? 1 : iron ? 6 : stone ? 4 : 2);
        CHECK_EQ_INT(item_count_max(id), is ? tool_uses(id) : id == ITEM_BUCKET ? BUCKET_STACK /* bkt- group */
                                                   : bucket_is(id)     ? 1
                                                                       : STACK_MAX);
        if (!is)
            CHECK_EQ_INT(tool_kind(id), TOOL_NONE);
    }
    CHECK_EQ_INT(tool_kind(ITEM_WOOD_PICKAXE), TOOL_PICKAXE);
    CHECK_EQ_INT(tool_kind(ITEM_STONE_PICKAXE), TOOL_PICKAXE);
    CHECK_EQ_INT(tool_kind(ITEM_WOOD_AXE), TOOL_AXE);
    CHECK_EQ_INT(tool_kind(ITEM_STONE_AXE), TOOL_AXE);
    CHECK_EQ_INT(tool_kind(ITEM_WOOD_SHOVEL), TOOL_SHOVEL);
    CHECK_EQ_INT(tool_kind(ITEM_STONE_SHOVEL), TOOL_SHOVEL);
    /* Every id and count still fits world.dat's bytes. */
    CHECK_EQ_INT(ITEM_END < ITEM_ID_BAD && TOOL_STONE_USES <= 255, 1); /* overnight 11-30: ids in 16 bits */
    /* Which tool each block wants: ten a pickaxe, seven an axe, seven a
     * shovel; all the pickaxe's but ice need one to drop anything. */
    for (b = BLOCK_AIR; b < BLOCK_COUNT; b++) {
        int w = tool_wants(b);

        CHECK_EQ_INT(w >= TOOL_NONE && w <= TOOL_SHOVEL, 1);
        if (!mor_is(b) && !bld_is(b)) { /* the v0.4.0 blocks: counted in test_more_blk.c (BUILD-5 and on: test_piston.c) */
            wants[w]++;
            needed += tool_needed(b);
        }
        CHECK_EQ_INT(tool_needed(b), w == TOOL_PICKAXE && (!bld_is(b) || b == BLOCK_HOPPER || b == BLOCK_DROPPER) && b != BLOCK_ICE && b != BLOCK_PACKED_ICE && !block_is_rail(b)); /* row 6-06: a rail drops by hand too; blk-: packed ice as ice; BUILD-6: hopper, dropper need one */
        /* Only a pickaxe, of either kind, gets what needs one. */
        CHECK_EQ_INT(tool_harvests(b, HAND), !tool_needed(b));
        CHECK_EQ_INT(tool_harvests(b, ITEM_STICK), !tool_needed(b));
        CHECK_EQ_INT(tool_harvests(b, BLOCK_STONE), !tool_needed(b));
        CHECK_EQ_INT(tool_harvests(b, ITEM_STONE_AXE), !tool_needed(b));
        CHECK_EQ_INT(tool_harvests(b, ITEM_WOOD_SHOVEL), !tool_needed(b));
        /* cav- group: iron ore wants stone or better, gold and diamond iron */
        if (mor_is(b)) /* the v0.4.0 blocks: their tiers are checked in test_more_blk.c */
            continue;
        CHECK_EQ_INT(tool_harvests(b, ITEM_WOOD_PICKAXE), b != BLOCK_IRON_ORE && b != BLOCK_GOLD_ORE && b != BLOCK_DIAMOND_ORE && b != BLOCK_LAPIS_ORE && b != BLOCK_RED_ORE && b != BLOCK_EMERALD_ORE); /* vil-: emerald ore as iron; dye-: lapis as iron; circ-: red ore too */
        CHECK_EQ_INT(tool_harvests(b, ITEM_STONE_PICKAXE), b != BLOCK_GOLD_ORE && b != BLOCK_DIAMOND_ORE && b != BLOCK_EMERALD_ORE);
        CHECK_EQ_INT(tool_harvests(b, ITEM_IRON_PICKAXE), 1);
    }
    CHECK_EQ_INT(wants[TOOL_PICKAXE], 24 + 6 + 1 + 4 + 10 + 1 + 1 + 1 + 1); /* dye-: lapis ore; circ-: red ore; und-: cinderrock */ /* blk-: bricks, 3 stone bricks, smooth stone, 2 sandstones, packed ice, obsidian, the lantern; sto-: the enchanting table; cav- the 4 ores */ /* shp-: the cobblestone, stone and sandstone stairs and slabs;  row 5-09: and the furnace's 4 ids; row 6-06 the rail's 10 */
    CHECK_EQ_INT(wants[TOOL_AXE], 36 + 5 + 1 + 10 + 4 + 8); /* dye-: the cocoa pod's 4 ids; cocoa-: and its 8 young ones */ /* blk-: 5 planks, the bookshelf, 3 pumpkins, the melon; sto-: the barrel */ /* shp-: the oak stairs, slab, trapdoor, fence and gate;  row 5-09: and the crafting table, and the chest's 4 ids; row 5-10 the ladder's 4, the door's 16; row 7-10 the sign's 4 */
    CHECK_EQ_INT(wants[TOOL_SHOVEL], 7 + 1 + 1); /* blk-: clay; und-: ash sand */
    CHECK_EQ_INT(needed, 13 + 6 + 1 + 4 + 9 + 1 + 1 + 1 + 1); /* dye-: lapis ore; circ-: red ore; und-: cinderrock */ /* blk-: all its pickaxe's but packed ice; sto-: the enchanting table; cav- the 4 ores */ /* shp-: the stone kinds' stairs and slabs */
    CHECK_EQ_INT(tool_wants(BLOCK_STONE), TOOL_PICKAXE);
    CHECK_EQ_INT(tool_wants(BLOCK_TERRACOTTA_RED), TOOL_PICKAXE);
    CHECK_EQ_INT(tool_wants(BLOCK_JUNGLE_LOG), TOOL_AXE);
    CHECK_EQ_INT(tool_wants(BLOCK_PLANKS), TOOL_AXE);
    CHECK_EQ_INT(tool_wants(BLOCK_GRASS), TOOL_SHOVEL);
    CHECK_EQ_INT(tool_wants(BLOCK_SNOW), TOOL_SHOVEL);
    CHECK_EQ_INT(tool_wants(BLOCK_OAK_LEAVES), TOOL_NONE);
    CHECK_EQ_INT(tool_wants(BLOCK_TORCH), TOOL_NONE);
    CHECK_EQ_INT(tool_wants(BLOCK_WATER), TOOL_NONE);
    CHECK_EQ_INT(tool_needed(BLOCK_COBBLESTONE) && tool_needed(BLOCK_SANDSTONE), 1);
}

/* How many of id the live drops hold. */
static int held_of(const Dropped *d, int id)
{
    int k, n = 0;

    for (k = 0; k < DROPPED_MAX; k++)
        if (d->d[k].live && d->d[k].id == id)
            n += d->d[k].count;
    return n;
}

static void test_harvest(void)
{
    Dropped d;

    /* Stone: nothing by hand or with the wrong tool, cobblestone with a pickaxe. */
    dropped_init(&d);
    CHECK_EQ_INT(use_broke(&d, &k_survival, 5u, 3, 64, 0, BLOCK_STONE, BLOCK_AIR, HAND), 0);
    CHECK_EQ_INT(use_broke(&d, &k_survival, 5u, 3, 64, 0, BLOCK_STONE, BLOCK_AIR, ITEM_STICK), 0);
    CHECK_EQ_INT(use_broke(&d, &k_survival, 5u, 3, 64, 0, BLOCK_STONE, BLOCK_AIR, ITEM_STONE_AXE), 0);
    CHECK_EQ_INT(use_broke(&d, &k_survival, 5u, 3, 64, 0, BLOCK_COBBLESTONE, BLOCK_AIR, HAND), 0);
    CHECK_EQ_INT(use_broke(&d, &k_survival, 5u, 3, 64, 0, BLOCK_TERRACOTTA, BLOCK_AIR, HAND), 0);
    CHECK_EQ_INT(dropped_live(&d), 0);
    CHECK_EQ_INT(use_broke(&d, &k_survival, 5u, 3, 64, 0, BLOCK_STONE, BLOCK_AIR, ITEM_WOOD_PICKAXE), 1);
    CHECK_EQ_INT(use_broke(&d, &k_survival, 5u, 3, 64, 0, BLOCK_STONE, BLOCK_AIR, ITEM_STONE_PICKAXE), 1);
    CHECK_EQ_INT(held_of(&d, BLOCK_COBBLESTONE), 2);
    CHECK_EQ_INT(use_broke(&d, &k_survival, 5u, 3, 64, 0, BLOCK_SANDSTONE, BLOCK_AIR, ITEM_WOOD_PICKAXE), 1);
    CHECK_EQ_INT(held_of(&d, BLOCK_SANDSTONE), 1);
    /* What stood on stone broken by hand still drops. */
    dropped_init(&d);
    CHECK_EQ_INT(use_broke(&d, &k_survival, 5u, 3, 64, 0, BLOCK_STONE, BLOCK_TORCH, HAND), 1);
    CHECK_EQ_INT(held_of(&d, BLOCK_TORCH) == 1 && held_of(&d, BLOCK_COBBLESTONE) == 0, 1);
    /* Dirt and logs drop by hand as before; ice never drops anything. */
    dropped_init(&d);
    CHECK_EQ_INT(use_broke(&d, &k_survival, 5u, 3, 64, 0, BLOCK_DIRT, BLOCK_AIR, HAND), 1);
    CHECK_EQ_INT(use_broke(&d, &k_survival, 5u, 3, 64, 0, BLOCK_LOG, BLOCK_AIR, ITEM_WOOD_PICKAXE), 1);
    CHECK_EQ_INT(use_broke(&d, &k_survival, 5u, 3, 64, 0, BLOCK_ICE, BLOCK_AIR, ITEM_STONE_PICKAXE), 0);
    CHECK_EQ_INT(held_of(&d, BLOCK_DIRT) == 1 && held_of(&d, BLOCK_LOG) == 1, 1);
    /* Creative: never anything, pickaxe or not. */
    dropped_init(&d);
    CHECK_EQ_INT(use_broke(&d, &k_creative, 5u, 3, 64, 0, BLOCK_STONE, BLOCK_AIR, ITEM_STONE_PICKAXE), 0);
    CHECK_EQ_INT(dropped_live(&d), 0);
}

static void test_wear(void)
{
    Hotbar hb;

    hotbar_init(&hb);
    hb.chosen = 6;
    hb.block[6] = ITEM_WOOD_PICKAXE;
    hb.count[6] = TOOL_WOOD_USES;
    /* One use for each block mined, whatever the block. */
    use_wore(&hb, &k_survival, BLOCK_STONE);
    CHECK_EQ_INT(hb.count[6], TOOL_WOOD_USES - 1);
    use_wore(&hb, &k_survival, BLOCK_DIRT);
    CHECK_EQ_INT(hb.count[6], TOOL_WOOD_USES - 2);
    /* Not for what breaks at once, or never breaks. */
    use_wore(&hb, &k_survival, BLOCK_TORCH);
    use_wore(&hb, &k_survival, BLOCK_AIR);
    use_wore(&hb, &k_survival, BLOCK_WATER);
    CHECK_EQ_INT(hb.count[6], TOOL_WOOD_USES - 2);
    /* Not in creative. */
    use_wore(&hb, &k_creative, BLOCK_STONE);
    CHECK_EQ_INT(hb.count[6], TOOL_WOOD_USES - 2);
    /* Only a tool, and only the chosen slot's. */
    hb.chosen = 1; /* dirt */
    use_wore(&hb, &k_survival, BLOCK_STONE);
    CHECK_EQ_INT(hb.block[1] == BLOCK_DIRT && hb.count[1] == 1, 1);
    CHECK_EQ_INT(hb.count[6], TOOL_WOOD_USES - 2);
    hb.chosen = 7; /* empty */
    use_wore(&hb, &k_survival, BLOCK_STONE);
    CHECK_EQ_INT(hb.block[7] == BLOCK_AIR && hb.count[7] == 0, 1);
    /* The last use breaks it: the slot empty. */
    hb.chosen = 6;
    hb.count[6] = 1;
    use_wore(&hb, &k_survival, BLOCK_LOG);
    CHECK_EQ_INT(hb.block[6] == BLOCK_AIR && hb.count[6] == 0, 1);
}

static void test_give(void)
{
    Hotbar hb;
    Bag bag;
    int s;

    hotbar_init(&hb); /* one each of grass, dirt, stone, torch, sand, then empty */
    bag_init(&bag);
    CHECK_EQ_INT(item_give_n(&hb, &bag, ITEM_WOOD_PICKAXE, TOOL_WOOD_USES), TOOL_WOOD_USES);
    CHECK_EQ_INT(hb.block[5] == ITEM_WOOD_PICKAXE && hb.count[5] == TOOL_WOOD_USES, 1);
    /* Another never joins it, even worn ones with room. */
    hb.count[5] = 20;
    CHECK_EQ_INT(item_give_n(&hb, &bag, ITEM_WOOD_PICKAXE, 10), 10);
    CHECK_EQ_INT(hb.count[5], 20);
    CHECK_EQ_INT(hb.block[6] == ITEM_WOOD_PICKAXE && hb.count[6] == 10, 1);
    /* Never more than a new one's uses. */
    CHECK_EQ_INT(item_give_n(&hb, &bag, ITEM_STONE_AXE, 200), 200);
    CHECK_EQ_INT(hb.block[7] == ITEM_STONE_AXE && hb.count[7] == TOOL_STONE_USES, 1);
    /* The hotbar full: the bag's first empty slot. */
    hb.block[8] = BLOCK_LOG;
    hb.count[8] = 3;
    bag.block[0] = BLOCK_DIRT;
    bag.count[0] = 5;
    CHECK_EQ_INT(item_give_n(&hb, &bag, ITEM_STONE_SHOVEL, 131), 131);
    CHECK_EQ_INT(bag.block[1] == ITEM_STONE_SHOVEL && bag.count[1] == 131, 1);
    /* No empty slot: nothing, nothing changed. */
    for (s = 0; s < BAG_SLOTS; s++)
        if (bag.block[s] == BLOCK_AIR) {
            bag.block[s] = BLOCK_SAND;
            bag.count[s] = 2;
        }
    CHECK_EQ_INT(item_give_n(&hb, &bag, ITEM_WOOD_AXE, TOOL_WOOD_USES), 0);
    CHECK_EQ_INT(item_give_n(&hb, &bag, ITEM_WOOD_PICKAXE, 1), 0);
    CHECK_EQ_INT(hb.count[5] == 20 && hb.count[6] == 10 && bag.count[1] == 131, 1);
    for (s = 2; s < BAG_SLOTS; s++)
        CHECK_EQ_INT(bag.block[s] == BLOCK_SAND && bag.count[s] == 2, 1);
    CHECK_EQ_INT(item_give_n(&hb, &bag, ITEM_WOOD_AXE, 0), 0);
}

static void test_drops(void)
{
    Dropped d;
    Hotbar hb;
    Bag bag;
    int k, s;

    /* A tool is one drop with all its uses, more than a stack's 64 too. */
    dropped_init(&d);
    dropped_pop(&d, 0.5f, 64.0f, 0.5f, ITEM_STONE_PICKAXE, TOOL_STONE_USES);
    CHECK_EQ_INT(dropped_live(&d), 1);
    CHECK_EQ_INT(held_of(&d, ITEM_STONE_PICKAXE), TOOL_STONE_USES);
    /* Another in the same place stays its own drop; sticks still join. */
    dropped_pop(&d, 0.5f, 64.0f, 0.5f, ITEM_STONE_PICKAXE, 7);
    CHECK_EQ_INT(dropped_live(&d), 2);
    dropped_pop(&d, 0.5f, 64.0f, 0.5f, ITEM_STICK, 3);
    dropped_pop(&d, 0.5f, 64.0f, 0.5f, ITEM_STICK, 2);
    CHECK_EQ_INT(dropped_live(&d), 3);
    CHECK_EQ_INT(held_of(&d, ITEM_STICK), 5);
    /* Even two worn ones that would fit in a stack together. */
    dropped_pop(&d, 0.5f, 64.0f, 0.5f, ITEM_WOOD_SHOVEL, 3);
    dropped_pop(&d, 0.5f, 64.0f, 0.5f, ITEM_WOOD_SHOVEL, 4);
    CHECK_EQ_INT(dropped_live(&d), 5);
    for (k = 0; k < DROPPED_MAX; k++)
        if (d.d[k].live && d.d[k].id == ITEM_WOOD_SHOVEL)
            d.d[k].live = false; /* out of the way of the pick-up below */
    /* Picked up into empty slots whole, one each. */
    for (k = 0; k < DROPPED_MAX; k++)
        d.d[k].age = 100.0f;
    hotbar_init(&hb);
    bag_init(&bag);
    for (s = 0; s < HOTBAR_SLOTS; s++)
        if (hb.block[s] == BLOCK_AIR) {
            hb.block[s] = BLOCK_GRAVEL;
            hb.count[s] = STACK_MAX;
        }
    for (s = 1; s < BAG_SLOTS; s++) {
        bag.block[s] = BLOCK_GRAVEL;
        bag.count[s] = STACK_MAX;
    }
    /* One empty slot: one tool and the sticks in, the other tool left. */
    CHECK_EQ_INT(dropped_pickup(&d, &hb, &bag, 0.5f, 64.0f, 0.5f) > 0, 1);
    CHECK_EQ_INT(bag.block[0], ITEM_STONE_PICKAXE);
    CHECK_EQ_INT(bag.count[0] == TOOL_STONE_USES || bag.count[0] == 7, 1);
    CHECK_EQ_INT(dropped_live(&d), 2); /* the other tool, and the sticks with nowhere to go */
    CHECK_EQ_INT(held_of(&d, ITEM_STONE_PICKAXE), bag.count[0] == 7 ? TOOL_STONE_USES : 7);
}

/* Bag slot s's and hotbar slot k's middles. */
static int bx(int s) { return BAG_X0 + (s % BAG_COLS) * HOTBAR_PITCH + HOTBAR_PITCH / 2; }
static int by(int s) { return BAG_Y0 + (s / BAG_COLS) * HOTBAR_PITCH + HOTBAR_PITCH / 2; }
static int hx(int k) { return HOTBAR_X0 + k * HOTBAR_PITCH + HOTBAR_PITCH / 2; }

static void test_tool_bag(void)
{
    Bag b;
    Hotbar hb;

    hotbar_init(&hb);
    bag_init(&b);
    hb.block[6] = ITEM_WOOD_PICKAXE;
    hb.count[6] = 30;
    b.block[2] = ITEM_WOOD_PICKAXE;
    b.count[2] = 40;
    CHECK_EQ_INT(bag_touch(&b, &hb, BAG_TAB_X + 3, BAG_TAB_Y + 3), 1); /* open */
    /* Two of a tool swap, never stack (30 onto 40 would make 64). */
    CHECK_EQ_INT(bag_touch(&b, &hb, hx(6), HOTBAR_Y0 + HOTBAR_PITCH / 2), 1);
    CHECK_EQ_INT(bag_touch(&b, &hb, bx(2), by(2)), 1);
    CHECK_EQ_INT(hb.block[6] == ITEM_WOOD_PICKAXE && hb.count[6] == 40, 1);
    CHECK_EQ_INT(b.block[2] == ITEM_WOOD_PICKAXE && b.count[2] == 30, 1);
    /* Into an empty slot whole. */
    CHECK_EQ_INT(bag_touch(&b, &hb, bx(2), by(2)), 1);
    CHECK_EQ_INT(bag_touch(&b, &hb, bx(20), by(20)), 1);
    CHECK_EQ_INT(b.block[2] == BLOCK_AIR && b.count[2] == 0, 1);
    CHECK_EQ_INT(b.block[20] == ITEM_WOOD_PICKAXE && b.count[20] == 30, 1);
}

/* A world.dat with nothing in it but a tool or two. */
static void plain_info(SaveInfo *info)
{
    memset(info, 0, sizeof *info);
    info->seed = 77u;
    info->y = 70.0f;
    info->daytime = 0.5f;
    weather_init(&info->weather, info->seed);
    info->rules = k_survival;
    info->health = 20;
    info->food = 20;
}

static void test_tool_save(void)
{
    static uint8_t buf[SAVE_INFO_SIZE];
    SaveInfo in, out;

    /* Uses left survive a save, past a stack's 64 too. */
    plain_info(&in);
    in.hotbar[0] = ITEM_STONE_PICKAXE;
    in.hotbar_count[0] = TOOL_STONE_USES;
    in.hotbar[1] = ITEM_WOOD_SHOVEL;
    in.hotbar_count[1] = 3;
    in.bag[5] = ITEM_STONE_AXE;
    in.bag_count[5] = 100;
    save_info_pack(&in, buf);
    CHECK_EQ_INT(save_info_unpack(buf, sizeof buf, &out), 1);
    CHECK_EQ_INT(out.hotbar[0] == ITEM_STONE_PICKAXE && out.hotbar_count[0] == TOOL_STONE_USES, 1);
    CHECK_EQ_INT(out.hotbar[1] == ITEM_WOOD_SHOVEL && out.hotbar_count[1] == 3, 1);
    CHECK_EQ_INT(out.bag[5] == ITEM_STONE_AXE && out.bag_count[5] == 100, 1);
    /* More uses than a new one has: refused, like an over-full stack. */
    in.hotbar_count[0] = TOOL_STONE_USES + 1;
    save_info_pack(&in, buf);
    CHECK_EQ_INT(save_info_unpack(buf, sizeof buf, &out), 0);
    in.hotbar_count[0] = TOOL_STONE_USES;
    in.bag[5] = ITEM_WOOD_AXE;
    in.bag_count[5] = TOOL_WOOD_USES + 1;
    save_info_pack(&in, buf);
    CHECK_EQ_INT(save_info_unpack(buf, sizeof buf, &out), 0);
    in.bag[5] = BLOCK_DIRT; /* and still for a block's 65 */
    in.bag_count[5] = STACK_MAX + 1;
    save_info_pack(&in, buf);
    CHECK_EQ_INT(save_info_unpack(buf, sizeof buf, &out), 0);
}

void test_tool(void)
{
    test_table();
    test_harvest();
    test_wear();
    test_give();
    test_drops();
    test_tool_bag();
    test_tool_save();
}
