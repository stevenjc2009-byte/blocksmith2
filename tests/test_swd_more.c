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
#include "recipe.h"
#include "save.h"
#include "test.h"
#include "tool.h"
#include "use.h"

/* Row 9-08: the iron, gold and diamond swords (Minecraft's recipes, 6, 4
 * and 7 damage, 250, 32 and 1561 uses), enchanted like the wood and stone
 * ones, in ids after every other so no saved id moves; and the sweep. */

static const GameRules k_survival = { GAMEMODE_SURVIVAL, DEATH_NORMAL };
static const GameRules k_creative = { GAMEMODE_CREATIVE, DEATH_NORMAL };
static const int k_new[3] = { ITEM_IRON_SWORD, ITEM_GOLD_SWORD, ITEM_DIAMOND_SWORD };
static const int k_dmg[3] = { 6, 4, 7 };

#define NO BLOCK_AIR
#define ST ITEM_STICK

static void ids(void)
{
    int s, kind, level, id, n, ok = 1;
    int seen[18];

    /* Pinned: every id there was before this row is where it was. */
    CHECK_EQ_INT(ITEM_WOOD_SWORD, 552);
    CHECK_EQ_INT(ITEM_STONE_SWORD, 553);
    CHECK_EQ_INT(ITEM_IRON_ENCH, 554);
    CHECK_EQ_INT(ITEM_INK_SAC, 564);
    CHECK_EQ_INT(ITEM_DYE_END, 583);
    CHECK_EQ_INT(ITEM_SWORD_ENCH, 583);
    CHECK_EQ_INT(ITEM_SWORD_ENCH_END, 595);
    CHECK_EQ_INT(ITEM_IRON_SWORD, 595); /* the new ones come straight after */
    CHECK_EQ_INT(ITEM_GOLD_SWORD, 596);
    CHECK_EQ_INT(ITEM_DIAMOND_SWORD, 597);
    CHECK_EQ_INT(ITEM_SWORD_ENCH2, 598);
    CHECK_EQ_INT(ITEM_SWORD_ENCH2_END - ITEM_SWORD_ENCH2, 18);
    CHECK_EQ_INT(ITEM_END >= ITEM_SWORD_ENCH2_END && ITEM_END < ITEM_ID_BAD, 1);
    memset(seen, 0, sizeof seen);
    for (s = 0; s < 3; s++) {
        int base = k_new[s];

        CHECK_EQ_INT(item_is(base) && item_slot_ok(base) && tool_is(base) && tool_kind(base) == TOOL_SWORD, 1);
        CHECK_EQ_INT(tool_base(base) == base && tool_variant(base) == -1 && tool_upgrade(base) == BLOCK_AIR, 1);
        CHECK_EQ_INT(ench_can(base) && enchant_ui_slot_ok(base), 1);
        for (kind = ENCH_EFFICIENCY; kind <= ENCH_SILK_TOUCH; kind++)
            for (level = 0; level <= ENCH_LEVEL_MAX + 1; level++) {
                int want = (kind == ENCH_SHARPNESS || kind == ENCH_UNBREAKING) && level >= 1 &&
                           level <= ENCH_LEVEL_MAX;

                id = ench_apply(base, kind, level);
                if (!want) {
                    ok &= id == BLOCK_AIR;
                    continue;
                }
                ok &= id >= ITEM_SWORD_ENCH2 && id < ITEM_SWORD_ENCH2_END;
                if (id < ITEM_SWORD_ENCH2 || id >= ITEM_SWORD_ENCH2_END)
                    continue;
                seen[id - ITEM_SWORD_ENCH2]++;
                ok &= ench_kind(id) == kind && ench_level(id) == level && ench_strip(id) == base;
                ok &= tool_base(id) == base && tool_kind(id) == TOOL_SWORD && tool_is(id) && !ench_can(id);
                ok &= tool_uses(id) == tool_uses(base) && item_count_max(id) == tool_uses(base);
                ok &= item_tile(id) == item_tile(base) && item_is(id) && item_slot_ok(id);
                ok &= ench_apply(id, ENCH_UNBREAKING, 1) == BLOCK_AIR && tool_upgrade(id) == BLOCK_AIR;
            }
    }
    CHECK_EQ_INT(ok, 1);
    for (n = 0; n < 18; n++)
        CHECK_EQ_INT(seen[n], 1); /* each enchanted id made exactly once */
    CHECK_EQ_INT(ench_kind(ITEM_SWORD_ENCH2 - 1), ENCH_NONE);
    CHECK_EQ_INT(ench_kind(ITEM_SWORD_ENCH2_END), ENCH_NONE);
    CHECK_EQ_INT(item_slot_ok(ITEM_END), 0);
    /* The old swords' enchanted ids still strip to the old swords. */
    CHECK_EQ_INT(ench_strip(ITEM_SWORD_ENCH), ITEM_WOOD_SWORD);
    CHECK_EQ_INT(ench_strip(ITEM_SWORD_ENCH_END - 1), ITEM_STONE_SWORD);
    CHECK_EQ_INT(ench_apply(ITEM_STONE_SWORD, ENCH_SHARPNESS, 3), ITEM_SWORD_ENCH_END - 1);
}

/* What the grid makes: id, n its count; BLOCK_AIR for nothing. */
static int makes(int a, int b, int c, int d, int e, int f, int g, int h, int i, int *n)
{
    int grid[CRAFT_CELLS] = { a, b, c, d, e, f, g, h, i };
    const Recipe *r = recipe_match(grid);

    *n = r != NULL ? r->n : 0;
    return r != NULL ? r->out : BLOCK_AIR;
}

static void recipes(void)
{
    static const int k_mat[3] = { ITEM_IRON_INGOT, ITEM_GOLD_INGOT, ITEM_DIAMOND };
    int s, col, n;

    for (s = 0; s < 3; s++) {
        int m = k_mat[s];

        for (col = 0; col < 3; col++) { /* any column of the 3 by 3 */
            int g[CRAFT_CELLS] = { NO, NO, NO, NO, NO, NO, NO, NO, NO };
            const Recipe *r;

            g[col] = g[3 + col] = m;
            g[6 + col] = ST;
            r = recipe_match(g);
            CHECK_EQ_INT(r != NULL && r->out == k_new[s] && r->n == tool_uses(k_new[s]), 1);
        }
        CHECK_EQ_INT(makes(m, NO, NO, m, NO, NO, ST, NO, NO, &n), k_new[s]);
        CHECK_EQ_INT(makes(m, m, ST, NO, NO, NO, NO, NO, NO, &n), BLOCK_AIR); /* lying down */
        CHECK_EQ_INT(makes(m, NO, NO, m, NO, NO, NO, NO, NO, &n), BLOCK_AIR); /* no stick */
        CHECK_EQ_INT(makes(ST, NO, NO, m, NO, NO, m, NO, NO, &n), BLOCK_AIR); /* upside down */
        CHECK_EQ_INT(makes(m, NO, NO, k_mat[(s + 1) % 3], NO, NO, ST, NO, NO, &n), BLOCK_AIR); /* mixed */
        CHECK_EQ_INT(makes(m, NO, NO, BLOCK_COBBLESTONE, NO, NO, ST, NO, NO, &n), BLOCK_AIR);
    }
    CHECK_EQ_INT(makes(ITEM_IRON_INGOT, NO, NO, ITEM_IRON_INGOT, NO, NO, ST, NO, NO, &n), ITEM_IRON_SWORD);
    CHECK_EQ_INT(n, 250);
    CHECK_EQ_INT(makes(ITEM_GOLD_INGOT, NO, NO, ITEM_GOLD_INGOT, NO, NO, ST, NO, NO, &n), ITEM_GOLD_SWORD);
    CHECK_EQ_INT(n, 32);
    CHECK_EQ_INT(makes(ITEM_DIAMOND, NO, NO, ITEM_DIAMOND, NO, NO, ST, NO, NO, &n), ITEM_DIAMOND_SWORD);
    CHECK_EQ_INT(n, TOOL_DIAMOND_SWORD_UNITS);
    /* The old swords and the pickaxe, bucket still craft as before. */
    CHECK_EQ_INT(makes(BLOCK_COBBLESTONE, NO, NO, BLOCK_COBBLESTONE, NO, NO, ST, NO, NO, &n), ITEM_STONE_SWORD);
    CHECK_EQ_INT(makes(ITEM_IRON_INGOT, ITEM_IRON_INGOT, ITEM_IRON_INGOT, NO, ST, NO, NO, ST, NO, &n),
                 ITEM_IRON_PICKAXE);
}

static Creatures s_cs;

static void spawn(int i, float x, float y, float z)
{
    Creature *c = &s_cs.c[i];

    memset(c, 0, sizeof *c);
    c->live = true;
    c->kind = CREATURE_COW; /* health 10 */
    c->x = x;
    c->y = y;
    c->z = z;
    c->t = -1.0f;
    c->rng = 77u;
}

/* Hits (the flash worn off between) to kill a cow with id in the hand, half points counted. */
static int hits_to_kill(int id)
{
    int n = 0, got;

    creatures_init(&s_cs);
    spawn(0, 0.0f, 64.0f, 0.0f);
    do {
        s_cs.c[0].hurt = 0.0f;
        got = creature_hit_half(&s_cs, 0, creature_damage_half(id), 1.0f, 0.0f);
        n++;
    } while (got == CREATURE_HIT_HURT && n < 100);
    return got == CREATURE_HIT_KILLED ? n : -1;
}

static void damage(void)
{
    int s, level, ok = 1;

    CHECK_EQ_INT(CREATURE_IRON_SWORD_DAMAGE, 6);
    CHECK_EQ_INT(CREATURE_GOLD_SWORD_DAMAGE, 4);
    CHECK_EQ_INT(CREATURE_DIAMOND_SWORD_DAMAGE, 7);
    for (s = 0; s < 3; s++) {
        int base = k_new[s];

        CHECK_EQ_INT(creature_damage(base), k_dmg[s]);
        CHECK_EQ_INT(creature_damage_half(base), k_dmg[s] * 2);
        for (level = 1; level <= ENCH_LEVEL_MAX; level++) {
            int id = ench_apply(base, ENCH_SHARPNESS, level);

            ok &= creature_damage_half(id) == k_dmg[s] * 2 + level + 1; /* Minecraft: 0.5 * level + 0.5 */
            ok &= creature_damage_half(ench_apply(base, ENCH_UNBREAKING, level)) == k_dmg[s] * 2;
        }
    }
    CHECK_EQ_INT(ok, 1);
    CHECK_EQ_INT(hits_to_kill(ITEM_IRON_SWORD), 2);    /* a cow's 10: 6, 12 */
    CHECK_EQ_INT(hits_to_kill(ITEM_GOLD_SWORD), 3);    /* 4, 8, 12 */
    CHECK_EQ_INT(hits_to_kill(ITEM_DIAMOND_SWORD), 2); /* 7, 14 */
    CHECK_EQ_INT(hits_to_kill(ITEM_STONE_SWORD), 2);
    CHECK_EQ_INT(hits_to_kill(ench_apply(ITEM_GOLD_SWORD, ENCH_SHARPNESS, 3)), 2); /* 4 + 2 = 6 */
}

/* Hits with the sword in slot 0 until it breaks: how many it took (max if never). */
static int hits_until_broken(int id, int max)
{
    Hotbar hb;
    Dropped d;
    int n;

    hotbar_init(&hb);
    dropped_init(&d);
    hb.chosen = 0;
    hb.block[0] = id;
    hb.count[0] = tool_uses(id);
    creatures_init(&s_cs);
    spawn(0, 0.0f, 64.0f, 0.0f);
    for (n = 0; n < max && hb.block[0] == id; n++) {
        s_cs.c[0].hurt = 0.0f;
        s_cs.c[0].harm = 0;
        s_cs.c[0].half = 0;
        use_hit(&d, &s_cs, &hb, &k_survival, 0, 1.0f, 0.0f);
    }
    return n;
}

static void durability(void)
{
    Hotbar hb;
    Bag bag;
    int s, seed;
    long total = 0;

    CHECK_EQ_INT(TOOL_IRON_SWORD_USES, 250);
    CHECK_EQ_INT(TOOL_GOLD_SWORD_USES, 32);
    CHECK_EQ_INT(TOOL_DIAMOND_SWORD_USES, 1561);
    CHECK_EQ_INT(TOOL_DIAMOND_SWORD_UNITS * TOOL_DIAMOND_SWORD_PER_UNIT, 1561); /* 223 counts of 7: fits a byte */
    CHECK_EQ_INT(TOOL_DIAMOND_SWORD_UNITS <= 255, 1);
    CHECK_EQ_INT(tool_uses(ITEM_IRON_SWORD), 250);
    CHECK_EQ_INT(tool_uses(ITEM_GOLD_SWORD), 32);
    CHECK_EQ_INT(tool_uses(ITEM_DIAMOND_SWORD), TOOL_DIAMOND_SWORD_UNITS);
    for (s = 0; s < 3; s++) {
        CHECK_EQ_INT(item_count_max(k_new[s]), tool_uses(k_new[s]));
        CHECK_EQ_INT(tool_wooden(k_new[s]) || furnace_fuel_ms(k_new[s]) > 0, 0); /* none burns */
        CHECK_EQ_INT(tool_harvests(BLOCK_STONE, k_new[s]), 0); /* not a pickaxe */
        CHECK_EQ_INT(tool_harvests(BLOCK_DIRT, k_new[s]), 1);
    }
    hotbar_init(&hb);
    bag_init(&bag);
    CHECK_EQ_INT(item_give_n(&hb, &bag, ITEM_DIAMOND_SWORD, TOOL_DIAMOND_SWORD_UNITS), TOOL_DIAMOND_SWORD_UNITS);
    /* Two uses a block broken, as the wood sword; not in creative. */
    ench_seed(5u);
    hb.chosen = 7;
    hb.block[7] = ITEM_IRON_SWORD;
    hb.count[7] = TOOL_IRON_SWORD_USES;
    use_wore(&hb, &k_survival, BLOCK_DIRT);
    use_wore(&hb, &k_creative, BLOCK_DIRT);
    CHECK_EQ_INT(hb.count[7], 250 - TOOL_SWORD_BLOCK_WEAR);
    hb.block[7] = ITEM_GOLD_SWORD;
    hb.count[7] = TOOL_GOLD_SWORD_USES;
    use_wore(&hb, &k_survival, BLOCK_DIRT);
    use_wore(&hb, &k_survival, BLOCK_COBWEB);
    CHECK_EQ_INT(hb.count[7], 32 - 2 * TOOL_SWORD_BLOCK_WEAR);
    /* One a hit: the iron sword's 250 hits, the gold one's 32, and it breaks on the last. */
    CHECK_EQ_INT(hits_until_broken(ITEM_IRON_SWORD, 1000), 250);
    CHECK_EQ_INT(hits_until_broken(ITEM_GOLD_SWORD, 1000), 32);
    /* Diamond: a count a seventh of the uses, so about 1561 hits, over a few seeds. */
    for (seed = 1; seed <= 4; seed++) {
        int n;

        ench_seed((uint32_t)seed * 2654435761u);
        n = hits_until_broken(ITEM_DIAMOND_SWORD, 6000);
        CHECK_EQ_INT(n > 1100 && n < 2100, 1);
        total += n;
    }
    CHECK_EQ_INT(total / 4 > 1400 && total / 4 < 1750, 1);
}

static uint32_t s_atlas[BLOCKTEX_TEXELS];

static uint32_t px(int tile, int x, int y)
{
    return s_atlas[((tile / BLOCKTEX_PER_ROW) * BLOCKTEX_TILE + y) * BLOCKTEX_SIZE +
                   (tile % BLOCKTEX_PER_ROW) * BLOCKTEX_TILE + x];
}

static void tiles(void)
{
    int s, x, y, handle;
    uint32_t shape[3], blade[3];

    CHECK_EQ_INT(TILE_IRON_SWORD, TILE_SPARE_FIRST);
    CHECK_EQ_INT(TILE_SWORDS_END, TILE_SPARE_FIRST + 3);
    for (s = 0; s < 3; s++) {
        CHECK_EQ_INT(item_tile(k_new[s]), TILE_IRON_SWORD + s);
        CHECK_EQ_INT(item_tile(ench_apply(k_new[s], ENCH_SHARPNESS, 2)), TILE_IRON_SWORD + s);
    }
    blocktex_build(s_atlas);
    for (s = 0; s < 3; s++) {
        int t = TILE_IRON_SWORD + s, solid = 0;
        uint32_t mask = 2166136261u;

        for (y = 0; y < BLOCKTEX_TILE; y++)
            for (x = 0; x < BLOCKTEX_TILE; x++) {
                mask = (mask ^ ((px(t, x, y) & 0xFF) != 0)) * 16777619u;
                solid += (px(t, x, y) & 0xFF) != 0;
            }
        shape[s] = mask;
        blade[s] = px(t, 9, 6); /* along the blade */
        CHECK_EQ_INT(solid > 25, 1);
        CHECK_EQ_INT(px(t, 0, 0), 0); /* clear corner: no longer a spare square */
    }
    CHECK_EQ_INT(shape[0] == shape[1] && shape[1] == shape[2], 1); /* one shape */
    {
        int r[3], g[3], b[3];

        for (s = 0; s < 3; s++) {
            r[s] = (int)(blade[s] >> 24);
            g[s] = (int)(blade[s] >> 16) & 255;
            b[s] = (int)(blade[s] >> 8) & 255;
        }
        CHECK_EQ_INT(r[0] > 120 && r[0] - b[0] <= 10 && b[0] - r[0] <= 10 && g[0] - r[0] <= 6, 1); /* iron: light grey */
        CHECK_EQ_INT(r[1] > g[1] && g[1] > b[1] && r[1] - b[1] > 100, 1);                          /* gold: yellow */
        CHECK_EQ_INT(b[2] > r[2] + 60 && g[2] > r[2] + 60, 1);                                     /* diamond: cyan */
    }
    /* Same brown handle as the stone sword's. */
    handle = 0;
    for (y = 0; y < BLOCKTEX_TILE; y++)
        for (x = 0; x < BLOCKTEX_TILE; x++)
            if ((px(TILE_STONE_SWORD, x, y) & 0xFF) != 0 && px(TILE_STONE_SWORD, x, y) == px(TILE_IRON_SWORD, x, y) &&
                (px(TILE_IRON_SWORD, x, y) >> 24) > 90 && x + y >= 11 && x + y <= 16)
                handle++;
    CHECK_EQ_INT(handle > 8, 1);
    /* The armor's pictures follow the three (blocktex_spare.h), then the bow's and the fire's; the spare tile after those is still the slate square. */
    CHECK_EQ_INT(TILE_ARMOR_FIRST, TILE_SWORDS_END);
    CHECK_EQ_INT(px(TILE_FIRE_END, 0, 0), 0xA0B4D0FFu);
    CHECK_EQ_INT(px(TILE_FIRE_END, 5, 3), 0x46566EFFu);
}

static uint8_t s_buf[SAVE_INFO_SIZE];

/* A save from before this row: the old swords' ids as literal numbers read
 * back as the same items, and the new ones are kept. */
static void old_save(void)
{
    SaveInfo in, out;
    int i;

    memset(&in, 0, sizeof in);
    in.seed = 9u;
    in.y = 70.0f;
    in.daytime = 0.25f;
    weather_init(&in.weather, in.seed);
    in.rules = k_survival;
    in.health = in.food = 20;
    in.hotbar[0] = 552; /* wood sword */
    in.hotbar_count[0] = 59;
    in.hotbar[1] = 553; /* stone sword */
    in.hotbar_count[1] = 131;
    in.hotbar[2] = 583; /* wood sword, Unbreaking I */
    in.hotbar_count[2] = 40;
    in.hotbar[3] = 594; /* stone sword, Sharpness III: the last of the old range */
    in.hotbar_count[3] = 100;
    in.bag[0] = 567;    /* white dye */
    in.bag_count[0] = 5;
    in.bag[1] = 564;    /* ink sac */
    in.bag_count[1] = 2;
    in.bag[2] = 520;    /* iron pickaxe */
    in.bag_count[2] = 250;
    for (i = 0; i < 3; i++) { /* and the new swords, plain and enchanted, to the last id */
        in.bag[4 + i] = k_new[i];
        in.bag_count[4 + i] = (uint8_t)tool_uses(k_new[i]);
    }
    in.bag[7] = ench_apply(ITEM_DIAMOND_SWORD, ENCH_SHARPNESS, 3);
    in.bag_count[7] = 99;
    in.bag[8] = ITEM_END - 1;
    in.bag_count[8] = 1;
    save_info_pack(&in, s_buf);
    memset(&out, 0x5A, sizeof out);
    CHECK_EQ_INT(save_info_unpack(s_buf, sizeof s_buf, &out), 1);
    CHECK_EQ_INT(out.hotbar[0] == ITEM_WOOD_SWORD && out.hotbar_count[0] == 59, 1);
    CHECK_EQ_INT(out.hotbar[1] == ITEM_STONE_SWORD && out.hotbar_count[1] == 131, 1);
    CHECK_EQ_INT(out.hotbar[2] == ench_apply(ITEM_WOOD_SWORD, ENCH_UNBREAKING, 1) && out.hotbar_count[2] == 40, 1);
    CHECK_EQ_INT(out.hotbar[3] == ench_apply(ITEM_STONE_SWORD, ENCH_SHARPNESS, 3) && out.hotbar_count[3] == 100, 1);
    CHECK_EQ_INT(ench_strip(out.hotbar[3]) == ITEM_STONE_SWORD && ench_level(out.hotbar[3]) == 3, 1);
    CHECK_EQ_INT(out.bag[0] == ITEM_DYE_WHITE && out.bag[1] == ITEM_INK_SAC && out.bag[2] == ITEM_IRON_PICKAXE, 1);
    for (i = 0; i < 3; i++)
        CHECK_EQ_INT(out.bag[4 + i] == k_new[i] && out.bag_count[4 + i] == tool_uses(k_new[i]), 1);
    CHECK_EQ_INT(out.bag[7] == ench_apply(ITEM_DIAMOND_SWORD, ENCH_SHARPNESS, 3) && out.bag_count[7] == 99, 1);
    CHECK_EQ_INT(out.bag[8] == ITEM_END - 1 && out.bag_count[8] == 1, 1);
    CHECK_EQ_INT(ench_strip(out.bag[7]) == ITEM_DIAMOND_SWORD && ench_kind(out.bag[7]) == ENCH_SHARPNESS, 1);
}

void test_swd_more(void)
{
    ids();
    recipes();
    damage();
    durability();
    tiles();
    old_save();
}
