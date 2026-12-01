#include "enchant.h"

#include <stddef.h>
#include <stdio.h>

#include "block.h"
#include "tool.h"

/* Enchanting (enchant.h). */

static uint32_t s_rng = 0x5EED1u;

/* swd-: id's place in the iron pickaxe's enchanted range (item.h's
 * ITEM_IRON_ENCH .. ITEM_IRON_ENCH_END), -1 if it is not in it. Every
 * mapping to and from that range is in this file. */
static int iron(int id)
{
    return id >= ITEM_IRON_ENCH && id < ITEM_IRON_ENCH_END ? id - ITEM_IRON_ENCH : -1;
}

/* swd-: id's place in the swords' enchanted range (item.h's
 * ITEM_SWORD_ENCH: sword * 6 + (Sharpness ? 3 : 0) + level - 1), -1 if not in it. */
static int sword(int id)
{
    return id >= ITEM_SWORD_ENCH && id < ITEM_SWORD_ENCH_END ? id - ITEM_SWORD_ENCH : -1;
}

bool ench_can(int id)
{
    return tool_variant(id) >= 0 || id == ITEM_IRON_PICKAXE || /* swd-: the iron pickaxe too */
           id == ITEM_WOOD_SWORD || id == ITEM_STONE_SWORD;    /* and the plain swords */
}

int ench_kind(int id)
{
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
    if (sword(id) >= 0) /* swd- */
        return sword(id) / 6 ? ITEM_STONE_SWORD : ITEM_WOOD_SWORD;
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
        return kind == ENCH_EFFICIENCY || kind == ENCH_UNBREAKING || kind == ENCH_SILK_TOUCH;
    case TOOL_AXE:
        return kind == ENCH_EFFICIENCY || kind == ENCH_UNBREAKING || kind == ENCH_SHARPNESS ||
               kind == ENCH_SILK_TOUCH;
    case TOOL_HOE:
        return kind == ENCH_UNBREAKING;
    case TOOL_SWORD: /* swd- */
        return kind == ENCH_SHARPNESS || kind == ENCH_UNBREAKING;
    default:
        return false;
    }
}

int ench_apply(int id, int kind, int level)
{
    int v = tool_variant(id);

    if (!ench_can(id) || !ench_allowed(id, kind) || level < 1 || level > ENCH_LEVEL_MAX)
        return BLOCK_AIR;
    if (id == ITEM_IRON_PICKAXE) /* swd-: its own range */
        return kind == ENCH_SILK_TOUCH ? (level == 1 ? ITEM_IRON_SILK : BLOCK_AIR)
                                       : ITEM_IRON_ENCH + (kind - 1) * ENCH_LEVEL_MAX + level - 1;
    if (tool_kind(id) == TOOL_SWORD) /* swd-: its own range too */
        return ITEM_SWORD_ENCH + (id == ITEM_STONE_SWORD) * 6 + (kind == ENCH_SHARPNESS) * ENCH_LEVEL_MAX +
               level - 1;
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
    case ENCH_SILK_TOUCH:  return 4;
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

bool ench_wears(int id)
{
    if (ench_kind(id) != ENCH_UNBREAKING)
        return true;
    s_rng = s_rng * 1664525u + 1013904223u;
    return (s_rng >> 16) % (uint32_t)(ench_level(id) + 1) == 0;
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
