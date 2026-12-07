#include <math.h>
#include <string.h>

#include "block.h"
#include "creature.h"
#include "dropped.h"
#include "ench_play.h"
#include "enchant.h"
#include "gamemode.h"
#include "hotbar.h"
#include "item.h"
#include "test.h"
#include "test_v040.h"
#include "tool.h"
#include "use.h"

/* PLAY-9: Fortune, Knockback and Looting: their ids, where they may go,
 * the table offering them, and what each does (ench_play.h). */

static const GameRules k_survival = { GAMEMODE_SURVIVAL, DEATH_NORMAL };
static Creatures s_cs;
static Dropped s_d;

static const int k_swords[5] = { ITEM_WOOD_SWORD, ITEM_STONE_SWORD, ITEM_IRON_SWORD, ITEM_GOLD_SWORD,
                                 ITEM_DIAMOND_SWORD };

/* kind at every level on id: its own id each, back to id when stripped. */
static int round_trip(int id, int kind)
{
    int l, ok = 1;

    for (l = 1; l <= ENCH_LEVEL_MAX; l++) {
        int e = ench_apply(id, kind, l);

        ok &= e != BLOCK_AIR && e < ITEM_END && item_is(e) && ench_kind(e) == kind && ench_level(e) == l &&
              ench_strip(e) == id && tool_is(e) && tool_kind(e) == tool_kind(id) && tool_uses(e) == tool_uses(id);
    }
    return ok;
}

static void check_ids(void)
{
    static unsigned char seen[ITEM_SWORD_ENCH3_END - ITEM_FORTUNE];
    int v, k, l, kind, bad = 0, made = 0;

    CHECK_EQ_INT(ITEM_FORTUNE > ITEM_SHEARS && ITEM_SWORD_ENCH3_END <= ITEM_END, 1); /* after every other item */
    memset(seen, 0, sizeof seen);
    for (v = 0; v <= ENCH_VARIANTS; v++) {
        int id = v < ENCH_VARIANTS ? tool_from_variant(v) : ITEM_IRON_PICKAXE;
        int digs = tool_kind(id) == TOOL_PICKAXE || tool_kind(id) == TOOL_SHOVEL || tool_kind(id) == TOOL_AXE;

        CHECK_EQ_INT(ench_allowed(id, ENCH_FORTUNE), digs);
        CHECK_EQ_INT(ench_allowed(id, ENCH_KNOCKBACK) || ench_allowed(id, ENCH_LOOTING), 0);
        if (digs) {
            bad += !round_trip(id, ENCH_FORTUNE);
            for (l = 1; l <= ENCH_LEVEL_MAX; l++, made++)
                seen[ench_apply(id, ENCH_FORTUNE, l) - ITEM_FORTUNE]++;
        } else {
            CHECK_EQ_INT(ench_apply(id, ENCH_FORTUNE, 1), BLOCK_AIR); /* a hoe: no */
        }
    }
    for (k = 0; k < 5; k++) {
        CHECK_EQ_INT(ench_allowed(k_swords[k], ENCH_FORTUNE), 0);
        for (kind = ENCH_KNOCKBACK; kind <= ENCH_LOOTING; kind++) {
            bad += !round_trip(k_swords[k], kind);
            for (l = 1; l <= ENCH_LEVEL_MAX; l++, made++)
                seen[ench_apply(k_swords[k], kind, l) - ITEM_FORTUNE]++;
        }
    }
    CHECK_EQ_INT(bad, 0);
    for (k = 0; k < (int)sizeof seen; k++)
        bad += seen[k] > 1; /* no two share an id */
    CHECK_EQ_INT(bad, 0);
    CHECK_EQ_INT(made, 19 * 3 + 5 * 2 * 3); /* 19 tools that dig (the iron pickaxe too), 5 swords, 3 levels */
    CHECK_EQ_INT(ench_apply(ench_apply(ITEM_STONE_PICKAXE, ENCH_FORTUNE, 1), ENCH_FORTUNE, 2), BLOCK_AIR); /* one a tool */
    CHECK_EQ_INT(ench_can(ench_apply(ITEM_IRON_SWORD, ENCH_LOOTING, 2)), 0);
    CHECK_EQ_INT(ench_kind(ITEM_IRON_SWORD) | ench_kind(ITEM_SHEARS), ENCH_NONE);
    CHECK_EQ_INT(strcmp(ench_name(ENCH_FORTUNE), "FORTUNE") | strcmp(ench_name(ENCH_KNOCKBACK), "KNOCKBACK") |
                     strcmp(ench_name(ENCH_LOOTING), "LOOTING"),
                 0);
}

static void check_offers(void)
{
    EnchOffer o[ENCH_OFFERS];
    int x, k, fortune = 0, knock = 0, loot = 0, hoe = 0;

    for (x = 0; x < 400; x++) {
        ench_offers(ITEM_STONE_PICKAXE, x, 64, x * 3, 10, o);
        for (k = 0; k < ENCH_OFFERS; k++)
            fortune += o[k].kind == ENCH_FORTUNE && o[k].level == k + 1;
        ench_offers(ITEM_IRON_SWORD, x, 64, x * 3, 10, o);
        for (k = 0; k < ENCH_OFFERS; k++) {
            knock += o[k].kind == ENCH_KNOCKBACK;
            loot += o[k].kind == ENCH_LOOTING;
        }
        ench_offers(ITEM_STONE_HOE, x, 64, x * 3, 10, o);
        for (k = 0; k < ENCH_OFFERS; k++)
            hoe += o[k].kind != ENCH_UNBREAKING;
    }
    CHECK_EQ_INT(fortune > 20, 1);
    CHECK_EQ_INT(knock > 100 && loot > 30 && knock > loot, 1); /* Knockback commoner, as Minecraft's */
    CHECK_EQ_INT(hoe, 0);
}

static void check_fortune(void)
{
    int f3 = ench_apply(ITEM_IRON_PICKAXE, ENCH_FORTUNE, 3), f1 = ench_apply(ITEM_STONE_PICKAXE, ENCH_FORTUNE, 1);
    int x, n, lo = 99, hi = 0, lo1 = 99, hi1 = 0, total = 0, plain = 0;

    for (x = 0; x < 800; x++) {
        n = ench_fortune_count(f3, BLOCK_DIAMOND_ORE, 1, 2026u, x, 20, x * 5);
        lo = n < lo ? n : lo;
        hi = n > hi ? n : hi;
        total += n;
        n = ench_fortune_count(f1, BLOCK_COAL_ORE, 1, 2026u, x, 20, x * 5);
        lo1 = n < lo1 ? n : lo1;
        hi1 = n > hi1 ? n : hi1;
        plain += ench_fortune_count(ITEM_IRON_PICKAXE, BLOCK_DIAMOND_ORE, 1, 2026u, x, 20, x * 5);
    }
    CHECK_EQ_INT(lo == 1 && hi == 4, 1); /* Fortune III: 1 .. 4 */
    CHECK_EQ_INT(lo1 == 1 && hi1 == 2, 1);
    CHECK_EQ_INT(total > 800 * 2 && total < 800 * 3, 1); /* Minecraft's 2.2 on average */
    CHECK_EQ_INT(plain, 800);
    CHECK_EQ_INT(ench_fortune_count(f3, BLOCK_DIAMOND_ORE, 1, 9u, 3, 4, 5),
                 ench_fortune_count(f3, BLOCK_DIAMOND_ORE, 1, 9u, 3, 4, 5)); /* the same each time */
    CHECK_EQ_INT(ench_fortune_count(f3, BLOCK_IRON_ORE, 1, 9u, 3, 4, 5) + ench_fortune_count(f3, BLOCK_STONE, 1, 9u, 3, 4, 5), 2);
    total = 0;
    for (x = 0; x < 100; x++) { /* broken: more diamonds than ores */
        dropped_init(&s_d);
        use_broke(&s_d, &k_survival, 77u, x, 12, 3, BLOCK_DIAMOND_ORE, BLOCK_AIR, f3);
        for (n = 0; n < DROPPED_MAX; n++)
            total += s_d.d[n].live && s_d.d[n].id == ITEM_DIAMOND ? s_d.d[n].count : 0;
    }
    CHECK_EQ_INT(total > 150, 1);
}

/* A pig at k, as new. */
static Creature *pig(int k)
{
    Creature *c = &s_cs.c[k];

    memset(c, 0, sizeof *c);
    c->live = true;
    c->kind = CREATURE_PIG;
    c->x = c->z = 2.5f;
    c->y = 11.0f;
    c->t = -1.0f;
    c->rng = 1234u + (uint32_t)k * 7919u;
    return c;
}

/* Meat dropped by killing 60 pigs with weapon. */
static int meat_of(int weapon)
{
    Hotbar hb;
    int k, t, n = 0;

    memset(&hb, 0, sizeof hb);
    for (k = 0; k < 60; k++) {
        pig(0)->rng = 1234u + (uint32_t)k * 7919u;
        dropped_init(&s_d);
        for (t = 0; t < 20 && s_cs.c[0].live; t++) {
            hb.block[0] = weapon;
            hb.count[0] = 100;
            s_cs.c[0].hurt = 0.0f;
            use_hit(&s_d, &s_cs, &hb, &k_survival, 0, 1.0f, 0.0f);
        }
        for (t = 0; t < DROPPED_MAX; t++)
            n += s_d.d[t].live && s_d.d[t].id == ITEM_RAW_PORK ? s_d.d[t].count : 0;
    }
    return n;
}

static void check_looting(void)
{
    int plain = meat_of(ITEM_IRON_SWORD), l3 = meat_of(ench_apply(ITEM_IRON_SWORD, ENCH_LOOTING, 3));
    int k, lo = 99, hi = 0;

    CHECK_EQ_INT(l3 > plain + 60, 1); /* about 1.5 more a kill */
    CHECK_EQ_INT(meat_of(ench_apply(ITEM_IRON_SWORD, ENCH_SHARPNESS, 1)) <= plain + 10, 1);
    for (k = 0; k < 300; k++) {
        int n = ench_looting_extra(ench_apply(ITEM_WOOD_SWORD, ENCH_LOOTING, 2), (uint32_t)k * 2654435761u);

        lo = n < lo ? n : lo;
        hi = n > hi ? n : hi;
    }
    CHECK_EQ_INT(lo == 0 && hi == 2, 1);
    CHECK_EQ_INT(ench_looting_extra(ITEM_WOOD_SWORD, 5u), 0);
}

/* How fast a pig flies off a hit from weapon. */
static float push_of(int weapon)
{
    Hotbar hb;
    Creature *c = pig(1);

    memset(&hb, 0, sizeof hb);
    hb.block[0] = weapon;
    hb.count[0] = 100;
    use_hit(&s_d, &s_cs, &hb, &k_survival, 1, 0.0f, 2.0f);
    return c->live ? sqrtf(c->vx * c->vx + c->vz * c->vz) : -1.0f;
}

static void check_knockback(void)
{
    float plain = push_of(ITEM_WOOD_SWORD), k2 = push_of(ench_apply(ITEM_WOOD_SWORD, ENCH_KNOCKBACK, 2));

    CHECK_EQ_INT(plain > 1.0f, 1);
    CHECK_EQ_INT(fabsf(k2 - plain * (1.0f + 2.0f * ENCH_KNOCK_PER_LEVEL)) < 0.01f, 1);
    CHECK_EQ_INT(s_cs.c[1].vz > 0.0f && fabsf(s_cs.c[1].vx) < 0.01f, 1); /* away along the hit */
    CHECK_EQ_INT(ench_knockback(ITEM_WOOD_SWORD) == 0.0f, 1);
}

void test_ench_play(void)
{
    check_ids();
    check_offers();
    check_fortune();
    check_looting();
    check_knockback();
}
