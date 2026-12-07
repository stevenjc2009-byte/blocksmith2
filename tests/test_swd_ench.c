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
#include "hotbar.h"
#include "item.h"
#include "mine.h"
#include "save.h"
#include "save_boxes.h"
#include "test.h"
#include "tool.h"
#include "use.h"

/* swd- group 2: the wood and stone swords enchanted as Minecraft's within
 * the kinds here (Sharpness and Unbreaking, no Efficiency or Silk Touch),
 * in ids of their own after the iron pickaxe's (item.h's ITEM_SWORD_ENCH),
 * Sharpness hitting harder; and a sword wearing TOOL_SWORD_BLOCK_WEAR uses
 * a block broken, one a hit. Ids pinned only to ITEM_DYE_END, as more
 * items may come after. */

static const GameRules k_survival = { GAMEMODE_SURVIVAL, DEATH_NORMAL };
static const GameRules k_creative = { GAMEMODE_CREATIVE, DEATH_NORMAL };
static const int k_sw[2] = { ITEM_WOOD_SWORD, ITEM_STONE_SWORD };

#define SW(s, kind, level) ench_apply(k_sw[s], kind, level)

static void ids(void)
{
    int s, kind, level, seen[12], ok = 1;

    memset(seen, 0, sizeof seen);
    CHECK_EQ_INT(ITEM_SWORD_ENCH, ITEM_DYE_END); /* after the dyes (merge 12-01) */
    CHECK_EQ_INT(ITEM_SWORD_ENCH_END - ITEM_SWORD_ENCH, 12);
    CHECK_EQ_INT(ITEM_END >= ITEM_SWORD_ENCH_END && ITEM_END < ITEM_ID_BAD, 1);
    CHECK_EQ_INT(SW(0, ENCH_UNBREAKING, 1), ITEM_SWORD_ENCH);
    CHECK_EQ_INT(SW(0, ENCH_SHARPNESS, 1), ITEM_SWORD_ENCH + 3);
    CHECK_EQ_INT(SW(1, ENCH_UNBREAKING, 2), ITEM_SWORD_ENCH + 7);
    CHECK_EQ_INT(SW(1, ENCH_SHARPNESS, 3), ITEM_SWORD_ENCH_END - 1);
    for (s = 0; s < 2; s++)
        for (kind = ENCH_EFFICIENCY; kind <= ENCH_SILK_TOUCH; kind++)
            for (level = 0; level <= ENCH_LEVEL_MAX + 1; level++) {
                int id = SW(s, kind, level), want = (kind == ENCH_SHARPNESS || kind == ENCH_UNBREAKING) &&
                                                     level >= 1 && level <= ENCH_LEVEL_MAX;

                CHECK_EQ_INT(ench_allowed(k_sw[s], kind), kind == ENCH_SHARPNESS || kind == ENCH_UNBREAKING);
                if (!want) {
                    ok &= id == BLOCK_AIR;
                    continue;
                }
                ok &= id >= ITEM_SWORD_ENCH && id < ITEM_SWORD_ENCH_END;
                if (id < ITEM_SWORD_ENCH || id >= ITEM_SWORD_ENCH_END)
                    continue;
                seen[id - ITEM_SWORD_ENCH]++;
                ok &= ench_kind(id) == kind && ench_level(id) == level && ench_strip(id) == k_sw[s];
                ok &= item_is(id) && item_slot_ok(id) && tool_is(id) && tool_kind(id) == TOOL_SWORD;
                ok &= tool_base(id) == k_sw[s] && tool_level(id) == 0 && tool_variant(id) == -1;
                ok &= tool_uses(id) == tool_uses(k_sw[s]) && item_count_max(id) == tool_uses(k_sw[s]);
                ok &= tool_speed(id) == tool_speed(k_sw[s]) && tool_tier(id) == 0;
                ok &= tool_upgrade(id) == BLOCK_AIR; /* enchanting only */
                ok &= !ench_can(id) && !enchant_ui_slot_ok(id) && ench_apply(id, ENCH_UNBREAKING, 1) == BLOCK_AIR;
                ok &= tool_sword_web(BLOCK_COBWEB, id);
                ok &= ench_speed(id) == 0;
                ok &= ench_damage(id) == (kind == ENCH_SHARPNESS ? (level + 1) / 2 : 0);
                /* as an enchanted wood pickaxe: not fuel */
                ok &= furnace_fuel_ms(id) == furnace_fuel_ms(ench_apply(ITEM_WOOD_PICKAXE, ENCH_UNBREAKING, 1));
            }
    CHECK_EQ_INT(ok, 1);
    for (s = 0; s < 12; s++)
        CHECK_EQ_INT(seen[s], 1);
    CHECK_EQ_INT(ench_kind(ITEM_IRON_ENCH_END - 1), ENCH_SILK_TOUCH); /* the iron pickaxe's last */
    CHECK_EQ_INT(ench_strip(ITEM_IRON_ENCH_END - 1), ITEM_IRON_PICKAXE);
    CHECK_EQ_INT(ench_kind(ITEM_SWORD_ENCH - 1), ENCH_NONE); /* the last dye, just before (merge 12-01) */
    CHECK_EQ_INT(ench_strip(ITEM_SWORD_ENCH - 1), ITEM_SWORD_ENCH - 1);
    CHECK_EQ_INT(ench_strip(ITEM_SWORD_ENCH_END) != ITEM_WOOD_SWORD && ench_strip(ITEM_SWORD_ENCH_END) != ITEM_STONE_SWORD,
                 1);
    CHECK_EQ_INT(ench_can(ITEM_WOOD_SWORD) && ench_can(ITEM_STONE_SWORD), 1);
}

static void tiles(void)
{
    int id;

    for (id = ITEM_SWORD_ENCH; id < ITEM_SWORD_ENCH_END; id++)
        CHECK_EQ_INT(item_tile(id), ench_strip(id) == ITEM_STONE_SWORD ? TILE_STONE_SWORD : TILE_WOOD_SWORD);
    CHECK_EQ_INT(item_tile(SW(0, ENCH_SHARPNESS, 2)), TILE_WOOD_SWORD);
    CHECK_EQ_INT(item_tile(SW(1, ENCH_UNBREAKING, 3)), TILE_STONE_SWORD);
}

static void offers(void)
{
    EnchOffer o[ENCH_OFFERS];
    int s, x, lvl, k, ok = 1, sharp = 0, unb = 0;

    for (s = 0; s < 2; s++)
        for (x = 0; x < 300; x++)
            for (lvl = 0; lvl < 6; lvl++) {
                ok &= ench_offers(k_sw[s], x, 64, x * 3, lvl, o) == ENCH_OFFERS;
                for (k = 0; k < ENCH_OFFERS; k++) {
                    ok &= o[k].kind == ENCH_SHARPNESS || o[k].kind == ENCH_UNBREAKING || o[k].kind == ENCH_KNOCKBACK ||
                          o[k].kind == ENCH_LOOTING; /* PLAY-9: and these two */
                    ok &= o[k].level == k + 1 && o[k].cost == k + 1; /* as the pickaxes' */
                    ok &= SW(s, o[k].kind, o[k].level) != BLOCK_AIR;
                    sharp += o[k].kind == ENCH_SHARPNESS;
                    unb += o[k].kind == ENCH_UNBREAKING;
                }
            }
    CHECK_EQ_INT(ok, 1);
    CHECK_EQ_INT(sharp > 0 && unb > 0, 1);
    CHECK_EQ_INT(sharp > unb, 1); /* weights 10 and 5 */
    CHECK_EQ_INT(ench_offers(SW(0, ENCH_SHARPNESS, 1), 0, 0, 0, 9, o), 0);
    CHECK_EQ_INT(ench_offers(SW(1, ENCH_UNBREAKING, 3), 0, 0, 0, 9, o), 0);
}

static Creatures s_cs;

static void pig(void)
{
    Creature *c = &s_cs.c[0];

    creatures_init(&s_cs);
    c->live = true;
    c->kind = CREATURE_PIG;
    c->t = -1.0f;
    c->rng = 99u;
}

/* Hits to kill a pig with id in the hand. */
static int hits_to_kill(int id)
{
    int n = 0, got;

    pig();
    do {
        s_cs.c[0].hurt = 0.0f;
        got = creature_hit(&s_cs, 0, creature_damage(id), 1.0f, 0.0f);
        n++;
    } while (got == CREATURE_HIT_HURT && n < 100);
    return got == CREATURE_HIT_KILLED ? n : -1;
}

static void damage(void)
{
    int s, level;

    for (s = 0; s < 2; s++) {
        int base = s ? CREATURE_STONE_SWORD_DAMAGE : CREATURE_WOOD_SWORD_DAMAGE;

        for (level = 1; level <= ENCH_LEVEL_MAX; level++) {
            CHECK_EQ_INT(creature_damage(SW(s, ENCH_SHARPNESS, level)), base + (level + 1) / 2); /* whole points; half points: test_sharp.c */
            CHECK_EQ_INT(creature_damage(SW(s, ENCH_UNBREAKING, level)), base);
        }
    }
    CHECK_EQ_INT(hits_to_kill(ITEM_WOOD_SWORD), 3);
    CHECK_EQ_INT(hits_to_kill(SW(0, ENCH_SHARPNESS, 1)), 2); /* 5, 10 */
    CHECK_EQ_INT(hits_to_kill(SW(1, ENCH_SHARPNESS, 3)), 2); /* 8, 16 */
    CHECK_EQ_INT(hits_to_kill(SW(1, ENCH_UNBREAKING, 3)), 2);
}

/* Uses left in the chosen slot after one use_wore() of block with id holding uses. */
static int after_block(const GameRules *r, int id, int uses, int block)
{
    Hotbar hb;

    hotbar_init(&hb);
    hb.chosen = 3;
    hb.block[3] = id;
    hb.count[3] = uses;
    use_wore(&hb, r, block);
    return hb.block[3] == BLOCK_AIR ? 0 : hb.count[3];
}

static void wear(void)
{
    Hotbar hb;
    Dropped d;
    int s, i, unb;

    for (s = 0; s < 2; s++) {
        int u = tool_uses(k_sw[s]);

        CHECK_EQ_INT(after_block(&k_survival, k_sw[s], u, BLOCK_DIRT), u - 2);
        CHECK_EQ_INT(after_block(&k_survival, k_sw[s], u, BLOCK_COBWEB), u - 2);
        CHECK_EQ_INT(after_block(&k_survival, SW(s, ENCH_SHARPNESS, 3), u, BLOCK_STONE), u - 2);
        CHECK_EQ_INT(after_block(&k_creative, k_sw[s], u, BLOCK_DIRT), u);
        CHECK_EQ_INT(after_block(&k_survival, k_sw[s], 2, BLOCK_DIRT), 0); /* the last two: gone */
        CHECK_EQ_INT(after_block(&k_survival, k_sw[s], 1, BLOCK_DIRT), 0);
    }
    CHECK_EQ_INT(after_block(&k_survival, ITEM_WOOD_PICKAXE, 59, BLOCK_DIRT), 58); /* other tools still 1 */
    CHECK_EQ_INT(after_block(&k_survival, ITEM_STONE_AXE, 131, BLOCK_LOG), 130);
    /* The last use gone empties the slot and touches no other. */
    hotbar_init(&hb);
    hb.chosen = 0;
    hb.block[0] = ITEM_STONE_SWORD;
    hb.count[0] = 1;
    hb.block[1] = ITEM_STONE_SWORD;
    hb.count[1] = 50;
    use_wore(&hb, &k_survival, BLOCK_DIRT);
    CHECK_EQ_INT(hb.block[0] == BLOCK_AIR && hb.count[0] == 0 && hb.count[1] == 50, 1);
    /* Unbreaking III spares each of the two uses alike: about a quarter worn. */
    ench_seed(4242u);
    unb = 0;
    for (i = 0; i < 1000; i++)
        unb += tool_uses(ITEM_STONE_SWORD) - after_block(&k_survival, SW(1, ENCH_UNBREAKING, 3), 131, BLOCK_DIRT);
    CHECK_EQ_INT(unb > 300 && unb < 700, 1);
    /* A hit wears one use. */
    for (s = 0; s < 2; s++) {
        hotbar_init(&hb);
        dropped_init(&d);
        hb.chosen = 2;
        hb.block[2] = k_sw[s];
        hb.count[2] = 40;
        pig();
        CHECK_EQ_INT(use_hit(&d, &s_cs, &hb, &k_survival, 0, 1.0f, 0.0f), CREATURE_HIT_HURT);
        CHECK_EQ_INT(hb.count[2], 39);
    }
}

static Boxes s_boxes, s_back;
static uint8_t s_bytes[SAVE_BOXES_MAX];

/* The enchanted swords in the hotbar, the bag and a box come back the same. */
static void saving(void)
{
    SaveInfo in, out;
    static uint8_t buf[SAVE_INFO_SIZE];
    size_t n;
    Box *b;

    memset(&in, 0, sizeof in);
    in.seed = 9u;
    in.y = 70.0f;
    in.daytime = 0.25f;
    weather_init(&in.weather, in.seed);
    in.rules = k_survival;
    in.health = in.food = 20;
    in.hotbar[1] = ITEM_SWORD_ENCH;
    in.hotbar_count[1] = 58;
    in.bag[3] = ITEM_SWORD_ENCH_END - 1;
    in.bag_count[3] = 130;
    in.bag[4] = SW(0, ENCH_SHARPNESS, 2);
    in.bag_count[4] = 1;
    save_info_pack(&in, buf);
    memset(&out, 0x5A, sizeof out);
    CHECK_EQ_INT(save_info_unpack(buf, sizeof buf, &out), 1);
    CHECK_EQ_INT(out.hotbar[1] == ITEM_SWORD_ENCH && out.hotbar_count[1] == 58, 1);
    CHECK_EQ_INT(out.bag[3] == ITEM_SWORD_ENCH_END - 1 && out.bag_count[3] == 130, 1);
    CHECK_EQ_INT(out.bag[4] == SW(0, ENCH_SHARPNESS, 2) && out.bag_count[4] == 1, 1);

    box_init(&s_boxes);
    box_init(&s_back);
    b = box_get(&s_boxes, -4, 61, 9);
    b->block[0] = SW(1, ENCH_SHARPNESS, 1);
    b->count[0] = 77;
    b->block[26] = ITEM_SWORD_ENCH_END - 1;
    b->count[26] = 3;
    n = save_boxes_size(&s_boxes);
    CHECK_EQ_INT(save_boxes_pack(&s_boxes, s_bytes) == n, 1);
    CHECK_EQ_INT(save_boxes_unpack(s_bytes, (long)n, &s_back), 1);
    b = box_at(&s_back, -4, 61, 9);
    CHECK_EQ_INT(b != NULL && b->block[0] == SW(1, ENCH_SHARPNESS, 1) && b->count[0] == 77, 1);
    CHECK_EQ_INT(b != NULL && b->block[26] == ITEM_SWORD_ENCH_END - 1 && b->count[26] == 3, 1);
}

void test_swd_ench(void)
{
    ids();
    tiles();
    offers();
    damage();
    wear();
    saving();
}
