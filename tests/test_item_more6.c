#include "bag.h"
#include "block.h"
#include "blocktex.h"
#include "chunk.h"
#include "creature.h"
#include "enchant.h"
#include "enchant_ui.h"
#include "farm.h"
#include "furnace.h"
#include "hotbar.h"
#include "item.h"
#include "item_more.h"
#include "mine.h"
#include "picker.h"
#include "test.h"
#include "test_item_more.h"
#include "tool.h"
#include "tool_more.h"
#include "use.h"
#include "world.h"

/* The v0.4.0 item picks, ITM-13: the iron, gold and diamond axes, shovels
 * and hoes (tool_more.h). The three kinds in the order of item.h, each in the
 * three metals. */

#define L 64
#define N 9
#define IRON 0
#define GOLD 1
#define DIAMOND 2

static const int IDS[N] = { ITEM_IRON_AXE,    ITEM_GOLD_AXE,    ITEM_DIAMOND_AXE,
                            ITEM_IRON_SHOVEL, ITEM_GOLD_SHOVEL, ITEM_DIAMOND_SHOVEL,
                            ITEM_IRON_HOE,    ITEM_GOLD_HOE,    ITEM_DIAMOND_HOE };
static const int KINDS[3] = { TOOL_AXE, TOOL_SHOVEL, TOOL_HOE };
static const int TILES[N] = { TILE_IRON_AXE,    TILE_GOLD_AXE,    TILE_DIAMOND_AXE,
                              TILE_IRON_SHOVEL, TILE_GOLD_SHOVEL, TILE_DIAMOND_SHOVEL,
                              TILE_IRON_HOE,    TILE_GOLD_HOE,    TILE_DIAMOND_HOE };
static World s_w;
static const GameRules k_survival = { GAMEMODE_SURVIVAL, DEATH_NORMAL };
static const GameRules k_creative = { GAMEMODE_CREATIVE, DEATH_NORMAL };

/* What each one is: a tool of its kind, never a wooden one, never upgraded
 * or enchanted. */
static void identity(void)
{
    int i, id;

    for (i = 0; i < N; i++) {
        id = IDS[i];
        CHECK_EQ_INT(tool_more_is(id), 1);
        CHECK_EQ_INT(tool_is(id), 1);
        CHECK_EQ_INT(tool_kind(id), KINDS[i / 3]);
        CHECK_EQ_INT(tool_base(id), id);
        CHECK_EQ_INT(tool_level(id), 0);
        CHECK_EQ_INT(tool_wooden(id), 0);          /* iron, gold and diamond do not burn */
        CHECK_EQ_INT(furnace_fuel_ms(id), 0);
        CHECK_EQ_INT(tool_variant(id), -1);        /* not one of the 24 that go up a level */
        CHECK_EQ_INT(tool_upgrade(id), BLOCK_AIR);
        CHECK_EQ_INT(ench_can(id), 0);             /* not enchanted */
        CHECK_EQ_INT(enchant_ui_slot_ok(id), 0);
        CHECK_EQ_INT(ench_kind(id), ENCH_NONE);
        CHECK_EQ_INT(tool_tier(id), 0);            /* not a pickaxe: no ore drops for it */
        CHECK_EQ_INT(item_count_max(id), tool_uses(id)); /* a slot holds its uses */
        CHECK_EQ_INT(item_tile(id), TILES[i]);
        CHECK_EQ_INT(item_more_tile(id), TILES[i]);
        CHECK_EQ_INT(im_listed(id), 1);
    }
    /* The neighbours are not them: the clock before, the end after. */
    CHECK_EQ_INT(tool_more_is(ITEM_CLOCK), 0);
    CHECK_EQ_INT(tool_is(ITEM_CLOCK), 0);
    CHECK_EQ_INT(tool_more_is(ITEM_DIAMOND_HOE + 1), 0);
    CHECK_EQ_INT(tool_more_kind(ITEM_CLOCK), TOOL_NONE);
    CHECK_EQ_INT(tool_more_speed(ITEM_WOOD_AXE), 0);
    CHECK_EQ_INT(tool_more_uses(ITEM_STONE_HOE), 0);
    CHECK_EQ_INT(tool_more_tile(ITEM_APPLE), -1);
    CHECK_EQ_INT(tool_more_diamond(ITEM_DIAMOND_SWORD), 0);
    /* The older tools keep their own, the wooden ones still burn. */
    CHECK_EQ_INT(tool_wooden(ITEM_WOOD_AXE), 1);
    CHECK_EQ_INT(furnace_fuel_ms(ITEM_WOOD_HOE) > 0, 1);
    CHECK_EQ_INT(tool_speed(ITEM_STONE_AXE), TOOL_STONE_SPEED);
    CHECK_EQ_INT(tool_uses(ITEM_STONE_HOE), TOOL_STONE_USES);
}

/* How fast and how long, and in which order: gold digs quickest and
 * wears out first, diamond lasts longest, iron between. */
static void numbers(void)
{
    int k;

    for (k = 0; k < 3; k++) {
        int iron = IDS[k * 3 + IRON], gold = IDS[k * 3 + GOLD], dia = IDS[k * 3 + DIAMOND];

        CHECK_EQ_INT(tool_speed(iron), TOOL_IRON_SPEED);
        CHECK_EQ_INT(tool_speed(dia), TOOL_DIAMOND_SPEED);
        CHECK_EQ_INT(tool_speed(gold), TOOL_GOLD_SPEED);
        CHECK_EQ_INT(tool_speed(iron) > TOOL_STONE_SPEED, 1);
        CHECK_EQ_INT(tool_speed(dia) > tool_speed(iron), 1);
        CHECK_EQ_INT(tool_speed(gold) > tool_speed(dia), 1);
        CHECK_EQ_INT(tool_uses(iron), TOOL_IRON_USES);
        CHECK_EQ_INT(tool_uses(gold), TOOL_GOLD_USES);
        CHECK_EQ_INT(tool_uses(dia), TOOL_DIAMOND_UNITS);
        CHECK_EQ_INT(tool_uses(gold) < TOOL_STONE_USES, 1);
        CHECK_EQ_INT(tool_uses(iron) > TOOL_STONE_USES, 1);
        CHECK_EQ_INT(tool_uses(dia) < 256, 1); /* a count byte in world.dat */
    }
    CHECK_EQ_INT(TOOL_DIAMOND_UNITS * TOOL_DIAMOND_SWORD_PER_UNIT, 1561);
    CHECK_EQ_INT(TOOL_IRON_SPEED, 6);
    CHECK_EQ_INT(TOOL_DIAMOND_SPEED, 8);
    CHECK_EQ_INT(TOOL_GOLD_SPEED, 12);
    CHECK_EQ_INT(TOOL_GOLD_USES, 32);
    CHECK_EQ_INT(tool_more_diamond(ITEM_DIAMOND_AXE) && tool_more_diamond(ITEM_DIAMOND_SHOVEL) &&
                     tool_more_diamond(ITEM_DIAMOND_HOE), 1);
    CHECK_EQ_INT(tool_more_diamond(ITEM_IRON_AXE) || tool_more_diamond(ITEM_GOLD_HOE), 0);
}

/* Digging: an axe on a log, a shovel on dirt, quicker than a stone one by
 * the speed's ratio; the wrong kind on the block no quicker than a hand. */
static void digging(void)
{
    int k, m;
    float log_t = mine_time(BLOCK_LOG), dirt_t = mine_time(BLOCK_DIRT);

    CHECK_EQ_INT(tool_wants(BLOCK_LOG), TOOL_AXE);
    CHECK_EQ_INT(tool_wants(BLOCK_DIRT), TOOL_SHOVEL);
    for (m = 0; m < 3; m++) {
        int axe = IDS[m], shovel = IDS[3 + m], hoe = IDS[6 + m];

        CHECK_NEAR(mine_time_with(BLOCK_LOG, axe), log_t / (float)tool_speed(axe), 0.0001);
        CHECK_NEAR(mine_time_with(BLOCK_DIRT, shovel), dirt_t / (float)tool_speed(shovel), 0.0001);
        CHECK_EQ_INT(mine_time_with(BLOCK_LOG, axe) < mine_time_with(BLOCK_LOG, ITEM_STONE_AXE), 1);
        CHECK_EQ_INT(mine_time_with(BLOCK_DIRT, shovel) < mine_time_with(BLOCK_DIRT, ITEM_STONE_SHOVEL), 1);
        CHECK_NEAR(mine_time_with(BLOCK_LOG, shovel), log_t, 0.0001); /* the wrong kind: a hand's time */
        CHECK_NEAR(mine_time_with(BLOCK_DIRT, axe), dirt_t, 0.0001);
        CHECK_NEAR(mine_time_with(BLOCK_DIRT, hoe), dirt_t, 0.0001);
    }
    CHECK_EQ_INT(mine_time_with(BLOCK_LOG, ITEM_GOLD_AXE) < mine_time_with(BLOCK_LOG, ITEM_DIAMOND_AXE), 1);
    CHECK_EQ_INT(mine_time_with(BLOCK_LOG, ITEM_DIAMOND_AXE) < mine_time_with(BLOCK_LOG, ITEM_IRON_AXE), 1);
    /* They drop what they dig (no pickaxe is needed for a log or dirt). */
    for (k = 0; k < N; k++)
        CHECK_EQ_INT(tool_harvests(BLOCK_LOG, IDS[k]) && tool_harvests(BLOCK_DIRT, IDS[k]), 1);
    /* But not stone: only a pickaxe breaks that for a drop. */
    for (k = 0; k < N; k++)
        CHECK_EQ_INT(tool_harvests(BLOCK_STONE, IDS[k]), 0);
}

/* Only a hoe tills; any of the three. */
static void tilling(void)
{
    int k;

    test_world_cleared(&s_w);
    for (k = 0; k < N; k++) {
        world_set(&s_w, k, L, 0, BLOCK_GRASS);
        CHECK_EQ_INT(farm_use(&s_w, IDS[k], k, L, 0), k >= 6 ? FARM_TILLED : FARM_NONE);
        CHECK_EQ_INT(world_get(&s_w, k, L, 0), k >= 6 ? BLOCK_FARMLAND : BLOCK_GRASS);
    }
}

/* A use is a count in survival, none in creative; a diamond one's count
 * goes one use in seven. */
static void wear(void)
{
    Hotbar hb;
    int k, worn;

    for (k = 0; k < N; k++) {
        int blk = k < 3 ? BLOCK_LOG : BLOCK_DIRT;

        hotbar_init(&hb);
        hb.chosen = 3;
        hb.block[3] = (uint16_t)IDS[k];
        hb.count[3] = (uint8_t)tool_uses(IDS[k]);
        use_wore(&hb, &k_creative, blk);
        CHECK_EQ_INT(hb.count[3], tool_uses(IDS[k]));
        if (k % 3 != DIAMOND) {
            use_wore(&hb, &k_survival, blk);
            CHECK_EQ_INT(hb.count[3], tool_uses(IDS[k]) - 1);
            use_wore(&hb, &k_survival, blk);
            use_wore(&hb, &k_survival, blk);
            CHECK_EQ_INT(hb.count[3], tool_uses(IDS[k]) - 3);
        }
    }
    /* A diamond axe: 700 blocks cost about 100 counts, not 700, and not 0. */
    hotbar_init(&hb);
    hb.chosen = 0;
    hb.block[0] = ITEM_DIAMOND_AXE;
    hb.count[0] = (uint8_t)tool_uses(ITEM_DIAMOND_AXE);
    for (k = 0; k < 700; k++)
        use_wore(&hb, &k_survival, BLOCK_LOG);
    worn = tool_uses(ITEM_DIAMOND_AXE) - hb.count[0];
    CHECK_EQ_INT(worn > 70 && worn < 130, 1);
    /* An iron one never spares one: it wears every time. */
    hotbar_init(&hb);
    hb.chosen = 0;
    hb.block[0] = ITEM_IRON_SHOVEL;
    hb.count[0] = (uint8_t)tool_uses(ITEM_IRON_SHOVEL);
    for (k = 0; k < 100; k++)
        use_wore(&hb, &k_survival, BLOCK_DIRT);
    CHECK_EQ_INT(hb.count[0], tool_uses(ITEM_IRON_SHOVEL) - 100);
    /* A last use takes the tool from the slot. */
    hotbar_init(&hb);
    hb.chosen = 0;
    hb.block[0] = ITEM_GOLD_AXE;
    hb.count[0] = 1;
    use_wore(&hb, &k_survival, BLOCK_LOG);
    CHECK_EQ_INT(hb.block[0], BLOCK_AIR);
}

/* A hit with one: as a stone tool, harder than a wooden one; a hoe too. */
static void hitting(void)
{
    int k;

    for (k = 0; k < N; k++) {
        CHECK_EQ_INT(creature_damage_half(IDS[k]), creature_damage_half(ITEM_STONE_AXE));
        CHECK_EQ_INT(creature_damage_half(IDS[k]) > creature_damage_half(ITEM_WOOD_AXE), 1);
        CHECK_EQ_INT(creature_damage_half(IDS[k]) > CREATURE_HAND_DAMAGE * 2, 1);
    }
}

/* Tools come whole into a slot, one to a slot, with their uses. */
static void giving(void)
{
    Hotbar hb;
    Bag bag;
    int k, s, found;

    for (k = 0; k < N; k++) {
        hotbar_init(&hb);
        bag_init(&bag);
        CHECK_EQ_INT(item_give_n(&hb, &bag, IDS[k], tool_uses(IDS[k])), tool_uses(IDS[k]));
        found = 0;
        for (s = 0; s < HOTBAR_SLOTS; s++)
            if (hb.block[s] == IDS[k]) {
                found++;
                CHECK_EQ_INT(hb.count[s], tool_uses(IDS[k]));
            }
        CHECK_EQ_INT(found, 1);
    }
}

/* How a recipe lays out: a shape of w x h cells (the cells row by row) put
 * at column ox of the grid. */
static void lay(int g[9], const int *cells, int w, int h, int ox)
{
    int x, y;

    im_grid(g, BLOCK_AIR, -1, 0);
    for (y = 0; y < h; y++)
        for (x = 0; x < w; x++)
            g[y * 3 + x + ox] = cells[y * w + x];
}

/* The recipes: three ingots or gems and two sticks in the stone tools' shapes. */
static void crafting(void)
{
    static const int METAL[3] = { ITEM_IRON_INGOT, ITEM_GOLD_INGOT, ITEM_DIAMOND };
    int g[9], m, n, st = ITEM_STICK, no = BLOCK_AIR;

    for (m = 0; m < 3; m++) {
        int x = METAL[m];
        const int axe[6] = { x, x, x, st, no, st }, shovel[3] = { x, st, st }, hoe[6] = { x, x, no, st, no, st };

        lay(g, axe, 2, 3, 0);
        CHECK_EQ_INT(im_makes(g, &n), IDS[m]);
        CHECK_EQ_INT(n, tool_uses(IDS[m]));
        lay(g, axe, 2, 3, 1); /* anywhere on the grid */
        CHECK_EQ_INT(im_makes(g, &n), IDS[m]);
        lay(g, shovel, 1, 3, 2);
        CHECK_EQ_INT(im_makes(g, &n), IDS[3 + m]);
        CHECK_EQ_INT(n, tool_uses(IDS[3 + m]));
        lay(g, hoe, 2, 3, 0);
        CHECK_EQ_INT(im_makes(g, &n), IDS[6 + m]);
        CHECK_EQ_INT(n, tool_uses(IDS[6 + m]));
        /* A different metal in one cell makes nothing. */
        lay(g, axe, 2, 3, 0);
        g[1] = METAL[(m + 1) % 3];
        CHECK_EQ_INT(im_makes(g, &n), BLOCK_AIR);
        lay(g, hoe, 2, 3, 0);
        g[1] = ITEM_STICK;
        CHECK_EQ_INT(im_makes(g, &n), BLOCK_AIR);
    }
    /* The mirrored axe and hoe are made where the stone ones are. */
    {
        const int stone_axe[6] = { BLOCK_COBBLESTONE, BLOCK_COBBLESTONE, st, BLOCK_COBBLESTONE, st, no };
        const int iron_axe[6] = { ITEM_IRON_INGOT, ITEM_IRON_INGOT, st, ITEM_IRON_INGOT, st, no };

        lay(g, stone_axe, 2, 3, 0);
        m = im_makes(g, &n);
        lay(g, iron_axe, 2, 3, 0);
        CHECK_EQ_INT(im_makes(g, &n) == ITEM_IRON_AXE, m == ITEM_STONE_AXE);
    }
    /* The swords, the pickaxe and the clock are still theirs. */
    {
        const int sword[3] = { ITEM_IRON_INGOT, ITEM_IRON_INGOT, st }, pick[9] = { ITEM_IRON_INGOT, ITEM_IRON_INGOT,
                                                                                   ITEM_IRON_INGOT, no, st, no, no, st, no };

        lay(g, sword, 1, 3, 0);
        CHECK_EQ_INT(im_makes(g, &n), ITEM_IRON_SWORD);
        lay(g, pick, 3, 3, 0);
        CHECK_EQ_INT(im_makes(g, &n), ITEM_IRON_PICKAXE);
    }
}

/* What kind of metal a tile's head is, by the texels that are only that
 * metal's (the handle is brown, the outline dark): iron grey, gold yellow,
 * diamond cyan. */
static void metals(int tile, int *iron, int *gold, int *dia)
{
    int x, y, c[3];

    *iron = *gold = *dia = 0;
    for (y = 0; y < BLOCKTEX_TILE; y++)
        for (x = 0; x < BLOCKTEX_TILE; x++) {
            im_texel(tile, x, y, c);
            *iron += c[0] >= 140 && c[2] - c[0] >= 0 && c[2] - c[0] <= 12;
            *gold += c[0] - c[1] >= 40 && c[0] - c[1] <= 48 && c[0] >= 170 && c[2] <= 100;
            *dia += c[0] <= 120 && c[1] >= 170 && c[2] >= c[1];
        }
}

static int same_tile(int a, int b)
{
    int x, y, ca[3], cb[3];

    for (y = 0; y < BLOCKTEX_TILE; y++)
        for (x = 0; x < BLOCKTEX_TILE; x++) {
            im_texel(a, x, y, ca);
            im_texel(b, x, y, cb);
            if (ca[0] != cb[0] || ca[1] != cb[1] || ca[2] != cb[2])
                return 0;
        }
    return 1;
}

/* Do the two tiles cover the same texels (clear is black, nothing drawn is)? */
static int same_shape(int a, int b)
{
    int x, y, ca[3], cb[3];

    for (y = 0; y < BLOCKTEX_TILE; y++)
        for (x = 0; x < BLOCKTEX_TILE; x++) {
            im_texel(a, x, y, ca);
            im_texel(b, x, y, cb);
            if (((ca[0] | ca[1] | ca[2]) != 0) != ((cb[0] | cb[1] | cb[2]) != 0))
                return 0;
        }
    return 1;
}

/* The icons: cut out, drawn in their metal, and each its own. */
static void art(void)
{
    int i, j, iron, gold, dia;

    for (i = 0; i < N; i++) {
        CHECK_EQ_INT(im_tile_solid(TILES[i]) > 20, 1);
        metals(TILES[i], &iron, &gold, &dia);
        CHECK_EQ_INT(iron > 5, i % 3 == IRON);
        CHECK_EQ_INT(gold > 5, i % 3 == GOLD);
        CHECK_EQ_INT(dia > 5, i % 3 == DIAMOND);
        /* the shape of the stone tool of its kind, in its metal */
        CHECK_EQ_INT(same_shape(TILES[i], i < 3 ? TILE_STONE_AXE : i < 6 ? TILE_STONE_SHOVEL : TILE_STONE_HOE), 1);
        for (j = i + 1; j < N; j++)
            CHECK_EQ_INT(same_tile(TILES[i], TILES[j]), 0);
    }
}

void test_item_more6(void)
{
    identity();
    numbers();
    digging();
    tilling();
    wear();
    hitting();
    giving();
    crafting();
    art();
}
