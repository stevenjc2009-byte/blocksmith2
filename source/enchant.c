#include "enchant.h"

#include <stddef.h>
#include <stdio.h>

#include "block.h"
#include "tool.h"
#include "tool_more.h"

/* Enchanting (enchant.h). */

static uint32_t s_rng = 0x5EED1u;

/* swd-: id's place in the iron pickaxe's enchanted range (item.h's
 * ITEM_IRON_ENCH .. ITEM_IRON_ENCH_END), -1 if it is not in it. Every
 * mapping to and from that range is in this file. */
static int iron(int id)
{
    return id >= ITEM_IRON_ENCH && id < ITEM_IRON_ENCH_END ? id - ITEM_IRON_ENCH : -1;
}

/* The five swords in the order their enchanted ids lie: wood and stone in
 * item.h's ITEM_SWORD_ENCH range, then (row 9-08) iron, gold and diamond in
 * ITEM_SWORD_ENCH2's. */
static const int SWORDS[5] = { ITEM_WOOD_SWORD, ITEM_STONE_SWORD, ITEM_IRON_SWORD, ITEM_GOLD_SWORD,
                               ITEM_DIAMOND_SWORD };

/* swd-: id's place among the swords' enchanted ids, sword * 6 + (Sharpness ?
 * 3 : 0) + level - 1 (sword 0 wood .. 4 diamond), -1 if it is none of them.
 * Every mapping to and from these ranges is in this file. */
static int sword(int id)
{
    if (id >= ITEM_SWORD_ENCH && id < ITEM_SWORD_ENCH_END)
        return id - ITEM_SWORD_ENCH;
    if (id >= ITEM_SWORD_ENCH2 && id < ITEM_SWORD_ENCH2_END) /* row 9-08 */
        return 12 + id - ITEM_SWORD_ENCH2;
    return -1;
}

/* PLAY-9: id's place in the Fortune range, v * 3 + level - 1 (v the tool's
 * variant, ENCH_VARIANTS the iron pickaxe), or in the swords' Knockback and
 * Looting range, sword * 6 + (Looting ? 3 : 0) + level - 1; -1 if not. */
static int fortune(int id)
{
    return id >= ITEM_FORTUNE && id < ITEM_FORTUNE_END ? id - ITEM_FORTUNE : -1;
}

static int sword3(int id)
{
    return id >= ITEM_SWORD_ENCH3 && id < ITEM_SWORD_ENCH3_END ? id - ITEM_SWORD_ENCH3 : -1;
}

/* The enchanted id at place n (sword()'s numbering). */
static int sword_id(int n)
{
    return n < 12 ? ITEM_SWORD_ENCH + n : ITEM_SWORD_ENCH2 + n - 12;
}

bool ench_can(int id)
{
    return tool_variant(id) >= 0 || id == ITEM_IRON_PICKAXE || /* swd-: the iron pickaxe too */
           id == ITEM_WOOD_SWORD || id == ITEM_STONE_SWORD ||  /* and the plain swords */
           (id >= ITEM_IRON_SWORD && id <= ITEM_DIAMOND_SWORD); /* row 9-08 */
}

int ench_kind(int id)
{
    if (fortune(id) >= 0) /* PLAY-9 */
        return ENCH_FORTUNE;
    if (sword3(id) >= 0)
        return sword3(id) % 6 >= ENCH_LEVEL_MAX ? ENCH_LOOTING : ENCH_KNOCKBACK;
    if (sword(id) >= 0) /* swd- */
        return sword(id) % 6 >= ENCH_LEVEL_MAX ? ENCH_SHARPNESS : ENCH_UNBREAKING;
    if (iron(id) >= 0) /* swd- */
        return id == ITEM_IRON_SILK ? ENCH_SILK_TOUCH : 1 + iron(id) / ENCH_LEVEL_MAX;
    if (id >= ITEM_SILK && id < ITEM_SILK_END) /* Silk Touch's own range, past every item */
        return ENCH_SILK_TOUCH;
    if (id < ITEM_ENCH || id >= ITEM_ENCH_END) /* cav- group: its items after */
        return ENCH_NONE;
    return 1 + (id - ITEM_ENCH) / ENCH_VARIANTS / ENCH_LEVEL_MAX;
}

int ench_level(int id)
{
    if (fortune(id) >= 0) /* PLAY-9 */
        return 1 + fortune(id) % ENCH_LEVEL_MAX;
    if (sword3(id) >= 0)
        return 1 + sword3(id) % ENCH_LEVEL_MAX;
    if (sword(id) >= 0) /* swd- */
        return 1 + sword(id) % ENCH_LEVEL_MAX;
    if (iron(id) >= 0) /* swd- */
        return id == ITEM_IRON_SILK ? 1 : 1 + iron(id) % ENCH_LEVEL_MAX;
    if (id >= ITEM_SILK && id < ITEM_SILK_END)
        return 1;
    if (id < ITEM_ENCH || id >= ITEM_ENCH_END) /* cav- group: its items after */
        return 0;
    return 1 + (id - ITEM_ENCH) / ENCH_VARIANTS % ENCH_LEVEL_MAX;
}

int ench_strip(int id)
{
    if (fortune(id) >= 0) /* PLAY-9 */
        return fortune(id) / ENCH_LEVEL_MAX == ENCH_VARIANTS ? ITEM_IRON_PICKAXE
                                                             : tool_from_variant(fortune(id) / ENCH_LEVEL_MAX);
    if (sword3(id) >= 0)
        return SWORDS[sword3(id) / 6];
    if (sword(id) >= 0) /* swd- */
        return SWORDS[sword(id) / 6];
    if (iron(id) >= 0) /* swd- */
        return ITEM_IRON_PICKAXE;
    if (id >= ITEM_SILK && id < ITEM_SILK_END)
        return tool_from_variant(id - ITEM_SILK);
    if (id < ITEM_ENCH || id >= ITEM_ENCH_END) /* cav- group: its items after */
        return id;
    return tool_from_variant((id - ITEM_ENCH) % ENCH_VARIANTS);
}

bool ench_allowed(int id, int kind)
{
    switch (tool_kind(id)) {
    case TOOL_PICKAXE:
    case TOOL_SHOVEL:
        return kind == ENCH_EFFICIENCY || kind == ENCH_UNBREAKING || kind == ENCH_SILK_TOUCH ||
               kind == ENCH_FORTUNE; /* PLAY-9 */
    case TOOL_AXE:
        return kind == ENCH_EFFICIENCY || kind == ENCH_UNBREAKING || kind == ENCH_SHARPNESS ||
               kind == ENCH_SILK_TOUCH || kind == ENCH_FORTUNE;
    case TOOL_HOE:
        return kind == ENCH_UNBREAKING;
    case TOOL_SWORD: /* swd- */
        return kind == ENCH_SHARPNESS || kind == ENCH_UNBREAKING || kind == ENCH_KNOCKBACK ||
               kind == ENCH_LOOTING; /* PLAY-9 */
    default:
        return false;
    }
}

int ench_apply(int id, int kind, int level)
{
    int v = tool_variant(id);

    if (!ench_can(id) || !ench_allowed(id, kind) || level < 1 || level > ENCH_LEVEL_MAX)
        return BLOCK_AIR;
    if (kind == ENCH_FORTUNE) /* PLAY-9: its own range */
        return ITEM_FORTUNE + (id == ITEM_IRON_PICKAXE ? ENCH_VARIANTS : v) * ENCH_LEVEL_MAX + level - 1;
    if (kind == ENCH_KNOCKBACK || kind == ENCH_LOOTING) {
        int s = 0;

        while (SWORDS[s] != id)
            s++;
        return ITEM_SWORD_ENCH3 + s * 6 + (kind == ENCH_LOOTING) * ENCH_LEVEL_MAX + level - 1;
    }
    if (id == ITEM_IRON_PICKAXE) /* swd-: its own range */
        return kind == ENCH_SILK_TOUCH ? (level == 1 ? ITEM_IRON_SILK : BLOCK_AIR)
                                       : ITEM_IRON_ENCH + (kind - 1) * ENCH_LEVEL_MAX + level - 1;
    if (tool_kind(id) == TOOL_SWORD) { /* swd-: its own ranges too */
        int s = 0;

        while (SWORDS[s] != id)
            s++;
        return sword_id(s * 6 + (kind == ENCH_SHARPNESS) * ENCH_LEVEL_MAX + level - 1);
    }
    if (kind == ENCH_SILK_TOUCH)
        return level == 1 ? ITEM_SILK + v : BLOCK_AIR;
    return ITEM_ENCH + ((kind - 1) * ENCH_LEVEL_MAX + level - 1) * ENCH_VARIANTS + v;
}

static uint32_t mix(uint32_t h)
{
    h ^= h >> 16;
    h *= 0x7FEB352Du;
    h ^= h >> 15;
    h *= 0x846CA68Bu;
    h ^= h >> 16;
    return h;
}

/* Minecraft's rarities: common 10, uncommon 5, and Silk Touch's "very rare"
 * as 4 here, only for the top offer. */
static uint32_t weight(int kind)
{
    switch (kind) {
    case ENCH_UNBREAKING:  return 5;
    case ENCH_KNOCKBACK:   return 5; /* PLAY-9 */
    case ENCH_SILK_TOUCH:  return 4;
    case ENCH_FORTUNE:     return 2; /* PLAY-9: rare, as Minecraft's */
    case ENCH_LOOTING:     return 2;
    default:               return 10;
    }
}

/* May offer k (0 .. ENCH_OFFERS - 1) for tool id be kind? Silk Touch only on the top one. */
static bool offered(int id, int kind, int k)
{
    return ench_allowed(id, kind) && (kind != ENCH_SILK_TOUCH || k == ENCH_OFFERS - 1);
}

int ench_offers(int id, int x, int y, int z, int xp_level, EnchOffer out[ENCH_OFFERS])
{
    int k;

    for (k = 0; k < ENCH_OFFERS; k++)
        out[k].kind = out[k].level = out[k].cost = 0;
    if (!ench_can(id))
        return 0; /* not a tool, a fishing rod, or enchanted already */
    if (!ench_allowed(id, ENCH_EFFICIENCY) && !ench_allowed(id, ENCH_UNBREAKING))
        return 0;
    for (k = 0; k < ENCH_OFFERS; k++) {
        uint32_t h = mix((uint32_t)id * 0x9E3779B1u ^ (uint32_t)x * 0x85EBCA77u ^
                         (uint32_t)y * 0xC2B2AE3Du ^ (uint32_t)z * 0x27D4EB2Fu ^
                         (uint32_t)xp_level * 0x165667B1u ^ (uint32_t)k * 0xD3A2646Cu);
        uint32_t total = 0, pick;
        int kind;

        for (kind = 1; kind <= ENCH_KINDS; kind++)
            if (offered(id, kind, k))
                total += weight(kind);
        pick = h % total;
        for (kind = 1; kind <= ENCH_KINDS; kind++) {
            if (!offered(id, kind, k))
                continue;
            if (pick < weight(kind))
                break;
            pick -= weight(kind);
        }
        out[k].kind = kind;
        out[k].level = kind == ENCH_SILK_TOUCH ? 1 : k + 1;
        out[k].cost = kind == ENCH_SILK_TOUCH ? ENCH_SILK_COST : k + 1;
    }
    return ENCH_OFFERS;
}

void ench_seed(uint32_t seed)
{
    s_rng = seed;
}

/* One step of the enchanting's random numbers, 0 .. n - 1. */
static uint32_t roll(uint32_t n)
{
    s_rng = s_rng * 1664525u + 1013904223u;
    return (s_rng >> 16) % n;
}

bool ench_wears(int id)
{
    if (ench_kind(id) == ENCH_UNBREAKING && roll((uint32_t)ench_level(id) + 1) != 0)
        return false;
    /* row 9-08: a diamond sword's count is a seventh of its uses (tool.h) */
    /* ITM-13: so is a diamond axe's, shovel's or hoe's */
    return (tool_base(id) != ITEM_DIAMOND_SWORD && !tool_more_diamond(id)) || roll(TOOL_DIAMOND_SWORD_PER_UNIT) == 0;
}

int ench_speed(int id)
{
    int l = ench_level(id);

    return ench_kind(id) == ENCH_EFFICIENCY ? l * l + 1 : 0;
}

int ench_damage_half(int id)
{
    return ench_kind(id) == ENCH_SHARPNESS ? ench_level(id) + 1 : 0; /* Minecraft: 0.5 * level + 0.5 */
}

int ench_damage(int id)
{
    return ench_damage_half(id) / 2;
}

const char *ench_name(int kind)
{
    switch (kind) {
    case ENCH_EFFICIENCY: return "EFFICIENCY";
    case ENCH_UNBREAKING: return "UNBREAKING";
    case ENCH_SHARPNESS:  return "SHARPNESS";
    case ENCH_SILK_TOUCH: return "SILK TOUCH";
    case ENCH_FORTUNE:    return "FORTUNE"; /* PLAY-9 */
    case ENCH_KNOCKBACK:  return "KNOCKBACK";
    case ENCH_LOOTING:    return "LOOTING";
    default:              return "";
    }
}

bool ench_has_levels(int kind)
{
    return kind != ENCH_SILK_TOUCH;
}

void ench_label(int kind, int level, char *out, size_t size)
{
    static const char *const k_roman[ENCH_LEVEL_MAX + 1] = { "", "I", "II", "III" };

    if (ench_has_levels(kind) && level >= 1 && level <= ENCH_LEVEL_MAX)
        snprintf(out, size, "%s %s", ench_name(kind), k_roman[level]);
    else
        snprintf(out, size, "%s", ench_name(kind));
}
