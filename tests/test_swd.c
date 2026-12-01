#include <stdint.h>
#include <string.h>

#include "bag.h"
#include "block.h"
#include "blocktex.h"
#include "creature.h"
#include "dropped.h"
#include "enchant.h"
#include "enchant_ui.h"
#include "furnace.h"
#include "hotbar.h"
#include "item.h"
#include "mine.h"
#include "recipe.h"
#include "test.h"
#include "tool.h"
#include "use.h"

/* swd- group: the wood and stone swords (Minecraft's: two planks or
 * cobblestone over a stick, 59 and 131 uses, 4 and 5 damage), a cobweb
 * taken quickly by one for a string (the wheat's string recipe gone), their
 * ids after every other item so no saved id moves. The iron pickaxe
 * enchanted: test_swd_iron.c. */

static const GameRules k_survival = { GAMEMODE_SURVIVAL, DEATH_NORMAL };
static const GameRules k_creative = { GAMEMODE_CREATIVE, DEATH_NORMAL };

#define NO BLOCK_AIR
#define PL BLOCK_PLANKS
#define CO BLOCK_COBBLESTONE
#define ST ITEM_STICK

/* What the grid (row by row, 3 by 3) makes: its id, n its count; BLOCK_AIR for nothing. */
static int makes(int a, int b, int c, int d, int e, int f, int g, int h, int i, int *n)
{
    int grid[CRAFT_CELLS] = { a, b, c, d, e, f, g, h, i };
    const Recipe *r = recipe_match(grid);

    *n = r != NULL ? r->n : 0;
    return r != NULL ? r->out : BLOCK_AIR;
}

static void ids(void)
{
    /* Pinned: the last items before keep theirs, the new ones come after. */
    CHECK_EQ_INT(ITEM_IRON_PICKAXE, 520);
    CHECK_EQ_INT(ITEM_SILK, 524);
    CHECK_EQ_INT(ITEM_LEATHER, 548);
    CHECK_EQ_INT(ITEM_IRON_NUGGET, 551);
    CHECK_EQ_INT(ITEM_WOOD_SWORD, 552);
    CHECK_EQ_INT(ITEM_STONE_SWORD, 553);
    CHECK_EQ_INT(ITEM_IRON_ENCH, 554);
    CHECK_EQ_INT(ITEM_IRON_SILK, 563);
    CHECK_EQ_INT(ITEM_IRON_ENCH_END, 564);
    CHECK_EQ_INT(ITEM_END >= ITEM_IRON_ENCH_END, 1); /* dye-: the dyes after it (test_dye.c) */
    CHECK_EQ_INT(ITEM_SWORD_ENCH, ITEM_DYE_END); /* swd- group 2: the swords enchanted after the dyes */
    CHECK_EQ_INT(ITEM_SWORD_ENCH_END, ITEM_SWORD_ENCH + 12);
    CHECK_EQ_INT(ITEM_END >= ITEM_SWORD_ENCH_END, 1); /* more may come after */
    CHECK_EQ_INT(ITEM_END < ITEM_ID_BAD, 1); /* 16 bits in world.dat */
    CHECK_EQ_INT(item_is(ITEM_WOOD_SWORD) && item_slot_ok(ITEM_STONE_SWORD), 1);
    CHECK_EQ_INT(item_is(ITEM_IRON_SILK) && item_slot_ok(ITEM_IRON_ENCH_END - 1), 1);
    CHECK_EQ_INT(item_slot_ok(ITEM_END), 0);
}

static void recipes(void)
{
    static const int k_planks[2] = { BLOCK_PLANKS, BLOCK_BIRCH_PLANKS };
    int i, n, col, made = 0;

    for (col = 0; col < 3; col++) { /* any column of the 3 by 3 */
        int g[CRAFT_CELLS] = { NO, NO, NO, NO, NO, NO, NO, NO, NO };
        const Recipe *r;

        g[col] = g[3 + col] = CO;
        g[6 + col] = ST;
        r = recipe_match(g);
        CHECK_EQ_INT(r != NULL && r->out == ITEM_STONE_SWORD && r->n == TOOL_STONE_USES, 1);
    }
    for (i = 0; i < 2; i++) { /* any planks, as Minecraft's */
        CHECK_EQ_INT(makes(k_planks[i], NO, NO, k_planks[i], NO, NO, ST, NO, NO, &n), ITEM_WOOD_SWORD);
        CHECK_EQ_INT(n, TOOL_WOOD_USES);
    }
    CHECK_EQ_INT(makes(NO, PL, NO, NO, PL, NO, NO, ST, NO, &n), ITEM_WOOD_SWORD);
    CHECK_EQ_INT(makes(PL, PL, ST, NO, NO, NO, NO, NO, NO, &n), BLOCK_AIR);  /* lying down: nothing */
    CHECK_EQ_INT(makes(PL, NO, NO, CO, NO, NO, ST, NO, NO, &n), BLOCK_AIR);  /* mixed */
    CHECK_EQ_INT(makes(ST, NO, NO, PL, NO, NO, PL, NO, NO, &n), BLOCK_AIR);  /* upside down */
    CHECK_EQ_INT(makes(CO, NO, NO, CO, NO, NO, CO, NO, NO, &n), BLOCK_AIR);  /* no stick */
    /* The wheat's string is gone: nothing makes string now, two wheat nothing. */
    for (i = 0; i < recipe_count(); i++)
        made += recipe_at(i)->out == ITEM_STRING;
    for (i = 0; i < recipe_blk_count(); i++)
        made += recipe_blk_at(i)->out == ITEM_STRING;
    for (i = 0; i < recipe_shape_count(); i++)
        made += recipe_shape_at(i)->out == ITEM_STRING;
    CHECK_EQ_INT(made, 0);
    CHECK_EQ_INT(makes(NO, ITEM_WHEAT, NO, NO, ITEM_WHEAT, NO, NO, NO, NO, &n), BLOCK_AIR);
    CHECK_EQ_INT(makes(ITEM_WHEAT, ITEM_WHEAT, NO, NO, NO, NO, NO, NO, NO, &n), BLOCK_AIR);
}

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

static void swords(void)
{
    static const int k_sw[2] = { ITEM_WOOD_SWORD, ITEM_STONE_SWORD };
    static const int k_uses[2] = { TOOL_WOOD_USES, TOOL_STONE_USES };
    Hotbar hb;
    Bag bag;
    int i;

    CHECK_EQ_INT(TOOL_WOOD_USES == 59 && TOOL_STONE_USES == 131, 1);
    for (i = 0; i < 2; i++) {
        int s = k_sw[i];

        CHECK_EQ_INT(tool_is(s) && tool_kind(s) == TOOL_SWORD, 1);
        CHECK_EQ_INT(tool_uses(s), k_uses[i]);
        CHECK_EQ_INT(item_count_max(s), k_uses[i]); /* the count is its uses left */
        CHECK_EQ_INT(tool_level(s) == 0 && tool_base(s) == s && tool_variant(s) == -1, 1);
        CHECK_EQ_INT(tool_upgrade(s), BLOCK_AIR);
        CHECK_EQ_INT(tool_harvests(BLOCK_STONE, s), 0); /* not a pickaxe */
        CHECK_EQ_INT(tool_harvests(BLOCK_DIRT, s), 1);
        CHECK_NEAR(mine_time_with(BLOCK_STONE, s), mine_time_with(BLOCK_STONE, BLOCK_AIR), 0.0001f);
        CHECK_NEAR(mine_time_with(BLOCK_DIRT, s), mine_time_with(BLOCK_DIRT, BLOCK_AIR), 0.0001f);
    }
    CHECK_EQ_INT(tool_speed(ITEM_WOOD_SWORD) == 2 && tool_speed(ITEM_STONE_SWORD) == 4, 1);
    CHECK_EQ_INT(tool_wooden(ITEM_WOOD_SWORD) && !tool_wooden(ITEM_STONE_SWORD), 1);
    CHECK_EQ_INT(furnace_fuel_ms(ITEM_WOOD_SWORD), furnace_fuel_ms(ITEM_WOOD_PICKAXE)); /* burns as Minecraft's */
    CHECK_EQ_INT(furnace_fuel_ms(ITEM_WOOD_SWORD) > 0 && furnace_fuel_ms(ITEM_STONE_SWORD) == 0, 1);
    /* One a slot, given whole. */
    hotbar_init(&hb);
    bag_init(&bag);
    CHECK_EQ_INT(item_give_n(&hb, &bag, ITEM_STONE_SWORD, TOOL_STONE_USES), TOOL_STONE_USES);
    for (i = 0; i < HOTBAR_SLOTS; i++)
        if (hb.block[i] == ITEM_STONE_SWORD)
            CHECK_EQ_INT(hb.count[i], TOOL_STONE_USES);
    /* Two uses worn for a block broken (a cobweb too), as Minecraft's; not in creative. */
    hb.chosen = 7;
    hb.block[7] = ITEM_WOOD_SWORD;
    hb.count[7] = TOOL_WOOD_USES;
    use_wore(&hb, &k_survival, BLOCK_COBWEB);
    use_wore(&hb, &k_survival, BLOCK_DIRT);
    use_wore(&hb, &k_creative, BLOCK_DIRT);
    CHECK_EQ_INT(hb.count[7], TOOL_WOOD_USES - 2 * TOOL_SWORD_BLOCK_WEAR);
    CHECK_EQ_INT(TOOL_SWORD_BLOCK_WEAR, 2);
    /* Enchanted (swd- group 2: test_swd_ench.c), not upgraded. */
    CHECK_EQ_INT(ench_can(ITEM_WOOD_SWORD) && ench_can(ITEM_STONE_SWORD), 1);
    CHECK_EQ_INT(enchant_ui_slot_ok(ITEM_WOOD_SWORD) && enchant_ui_slot_ok(ITEM_STONE_SWORD), 1);
}

static Creatures s_cs;

/* Hits to kill a pig with id in the hand, the flash let to wear off between. */
static int hits_to_kill(int id)
{
    Creature *c = &s_cs.c[0];
    int n = 0, got;

    creatures_init(&s_cs);
    c->live = true;
    c->kind = CREATURE_PIG;
    c->t = -1.0f;
    c->rng = 1234u;
    do {
        c->hurt = 0.0f;
        got = creature_hit(&s_cs, 0, creature_damage(id), 1.0f, 0.0f);
        n++;
    } while (got == CREATURE_HIT_HURT && n < 100);
    return got == CREATURE_HIT_KILLED ? n : -1;
}

static void damage(void)
{
    CHECK_EQ_INT(CREATURE_WOOD_SWORD_DAMAGE == 4 && CREATURE_STONE_SWORD_DAMAGE == 5, 1);
    CHECK_EQ_INT(creature_damage(ITEM_WOOD_SWORD), CREATURE_WOOD_SWORD_DAMAGE);
    CHECK_EQ_INT(creature_damage(ITEM_STONE_SWORD), CREATURE_STONE_SWORD_DAMAGE);
    CHECK_EQ_INT(creature_damage(ITEM_STONE_SWORD) > creature_damage(ITEM_STONE_AXE), 1); /* a sword hits hardest */
    CHECK_EQ_INT(hits_to_kill(ITEM_WOOD_SWORD), 3);  /* a pig's 10: 4, 8, 12 */
    CHECK_EQ_INT(hits_to_kill(ITEM_STONE_SWORD), 2); /* 5, 10 */
    CHECK_EQ_INT(hits_to_kill(BLOCK_AIR), 5);
}

/* Steps of dt until block breaks with tool; 0 if not within max. */
static int steps(int block, int tool, float dt, int max)
{
    Mine m;
    int k;

    mine_init(&m);
    for (k = 1; k <= max; k++)
        if (mine_step(&m, true, true, 1, 2, 3, block, tool, dt))
            return k;
    return 0;
}

static void cobweb(void)
{
    static const int k_not[6] = { BLOCK_AIR, ITEM_WOOD_PICKAXE, ITEM_STONE_AXE, ITEM_WOOD_SHOVEL,
                                  ITEM_IRON_PICKAXE, ITEM_STICK };
    int i, n;

    CHECK_NEAR(TOOL_SWORD_WEB_TIME, 0.4f, 0.0001f);
    CHECK_NEAR(mine_time_with(BLOCK_COBWEB, ITEM_WOOD_SWORD), 0.4f, 0.0001f);
    CHECK_NEAR(mine_time_with(BLOCK_COBWEB, ITEM_STONE_SWORD), 0.4f, 0.0001f);
    for (i = 0; i < 6; i++) {
        CHECK_NEAR(mine_time_with(BLOCK_COBWEB, k_not[i]), 20.0f, 0.0001f);
        CHECK_EQ_INT(dropped_one(&k_survival, BLOCK_COBWEB, k_not[i], &n), BLOCK_AIR);
    }
    CHECK_NEAR(mine_time_with(BLOCK_COBWEB, ench_apply(ITEM_IRON_PICKAXE, ENCH_EFFICIENCY, 3)), 20.0f, 0.0001f);
    i = steps(BLOCK_COBWEB, ITEM_STONE_SWORD, 0.05f, 1000); /* 0.4 s, float sums aside */
    CHECK_EQ_INT(i >= 8 && i <= 9, 1);
    i = steps(BLOCK_COBWEB, ITEM_WOOD_PICKAXE, 0.05f, 1000); /* 20 s */
    CHECK_EQ_INT(i >= 400 && i <= 401, 1);
    CHECK_EQ_INT(dropped_one(&k_survival, BLOCK_COBWEB, ITEM_WOOD_SWORD, &n), ITEM_STRING);
    CHECK_EQ_INT(n, 1);
    CHECK_EQ_INT(dropped_one(&k_survival, BLOCK_COBWEB, ITEM_STONE_SWORD, &n), ITEM_STRING);
    CHECK_EQ_INT(n, 1);
    CHECK_EQ_INT(dropped_one(&k_creative, BLOCK_COBWEB, ITEM_STONE_SWORD, &n), BLOCK_AIR);
    /* Anything else a sword breaks drops as a hand's would. */
    CHECK_EQ_INT(dropped_one(&k_survival, BLOCK_DIRT, ITEM_WOOD_SWORD, &n), BLOCK_DIRT);
    CHECK_EQ_INT(dropped_one(&k_survival, BLOCK_STONE, ITEM_STONE_SWORD, &n), BLOCK_AIR);
    CHECK_EQ_INT(dropped_one(&k_survival, BLOCK_SUGAR_CANE, ITEM_STONE_SWORD, &n), BLOCK_SUGAR_CANE);
}

static uint32_t s_atlas[BLOCKTEX_SIZE * BLOCKTEX_SIZE];

/* Tile t's pixels: *grey stone-grey ones, *wood a wood head's, and its mask's bits hashed. */
static uint32_t tile_look(int t, int *grey, int *wood)
{
    int tx = (t % BLOCKTEX_PER_ROW) * BLOCKTEX_TILE, ty = (t / BLOCKTEX_PER_ROW) * BLOCKTEX_TILE;
    int x, y;
    uint32_t mask = 2166136261u;

    *grey = *wood = 0;
    for (y = 0; y < BLOCKTEX_TILE; y++)
        for (x = 0; x < BLOCKTEX_TILE; x++) {
            uint32_t p = s_atlas[(ty + y) * BLOCKTEX_SIZE + tx + x];
            int r = (int)(p >> 24), g = (int)(p >> 16) & 255, b = (int)(p >> 8) & 255;

            mask = (mask ^ ((p & 0xFF) != 0)) * 16777619u;
            if ((p & 0xFF) == 0)
                continue;
            *grey += r == g && b >= g && b - g <= 6 && r >= 90;
            *wood += r >= 165 && r - b >= 40;
        }
    return mask;
}

static void tiles(void)
{
    int grey, wood, pg, pw;
    uint32_t ws, ss, wp;

    CHECK_EQ_INT(item_tile(ITEM_WOOD_SWORD), TILE_WOOD_SWORD);
    CHECK_EQ_INT(item_tile(ITEM_STONE_SWORD), TILE_STONE_SWORD);
    CHECK_EQ_INT(TILE_WOOD_SWORD >= TILE_ITM_FIRST && TILE_STONE_SWORD < TILE_ITM_END, 1);
    blocktex_build(s_atlas);
    ws = tile_look(TILE_WOOD_SWORD, &grey, &wood);
    wp = tile_look(TILE_WOOD_PICKAXE, &pg, &pw);
    CHECK_EQ_INT(grey == 0 && wood > 10, 1);  /* wood, as the wood pickaxe's head */
    CHECK_EQ_INT(pg == 0 && pw > 10, 1);
    ss = tile_look(TILE_STONE_SWORD, &grey, &wood);
    tile_look(TILE_STONE_PICKAXE, &pg, &pw);
    CHECK_EQ_INT(grey > 10 && wood == 0, 1);  /* grey, as the stone pickaxe's */
    CHECK_EQ_INT(pg > 10 && pw == 0, 1);
    CHECK_EQ_INT(ws == ss, 1);                /* one shape */
    CHECK_EQ_INT(ws != wp, 1);                /* not a pickaxe's */
}

void test_swd(void)
{
    ids();
    recipes();
    swords();
    damage();
    cobweb();
    tiles();
}
