#include "enchant.h"

#include <stddef.h>

#include "block.h"
#include "tool.h"

/* Enchanting (enchant.h). */

static uint32_t s_rng = 0x5EED1u;

int ench_kind(int id)
{
    if (id < ITEM_ENCH || id >= ITEM_ENCH_END) /* cav- group: its items after */
        return ENCH_NONE;
    return 1 + (id - ITEM_ENCH) / ENCH_VARIANTS / ENCH_LEVEL_MAX;
}

int ench_level(int id)
{
    if (id < ITEM_ENCH || id >= ITEM_ENCH_END) /* cav- group: its items after */
        return 0;
    return 1 + (id - ITEM_ENCH) / ENCH_VARIANTS % ENCH_LEVEL_MAX;
}

int ench_strip(int id)
{
    if (id < ITEM_ENCH || id >= ITEM_ENCH_END) /* cav- group: its items after */
        return id;
    return tool_from_variant((id - ITEM_ENCH) % ENCH_VARIANTS);
}

bool ench_allowed(int id, int kind)
{
    switch (tool_kind(id)) {
    case TOOL_PICKAXE:
    case TOOL_SHOVEL:
        return kind == ENCH_EFFICIENCY || kind == ENCH_UNBREAKING;
    case TOOL_AXE:
        return kind == ENCH_EFFICIENCY || kind == ENCH_UNBREAKING || kind == ENCH_SHARPNESS;
    case TOOL_HOE:
        return kind == ENCH_UNBREAKING;
    default:
        return false;
    }
}

int ench_apply(int id, int kind, int level)
{
    int v = tool_variant(id);

    if (v < 0 || !ench_allowed(id, kind) || level < 1 || level > ENCH_LEVEL_MAX)
        return BLOCK_AIR;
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

int ench_offers(int id, int x, int y, int z, int xp_level, EnchOffer out[ENCH_OFFERS])
{
    int kinds[ENCH_KINDS], n = 0, k;

    for (k = 0; k < ENCH_OFFERS; k++)
        out[k].kind = out[k].level = out[k].cost = 0;
    if (tool_variant(id) < 0)
        return 0; /* not a tool, a fishing rod, or enchanted already */
    for (k = 1; k <= ENCH_KINDS; k++)
        if (ench_allowed(id, k))
            kinds[n++] = k;
    if (n == 0)
        return 0;
    for (k = 0; k < ENCH_OFFERS; k++) {
        uint32_t h = mix((uint32_t)id * 0x9E3779B1u ^ (uint32_t)x * 0x85EBCA77u ^
                         (uint32_t)y * 0xC2B2AE3Du ^ (uint32_t)z * 0x27D4EB2Fu ^
                         (uint32_t)xp_level * 0x165667B1u ^ (uint32_t)k * 0xD3A2646Cu);

        out[k].kind = kinds[h % (uint32_t)n];
        out[k].level = k + 1;
        out[k].cost = k + 1;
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

int ench_damage(int id)
{
    return ench_kind(id) == ENCH_SHARPNESS ? ench_level(id) : 0;
}

const char *ench_name(int kind)
{
    switch (kind) {
    case ENCH_EFFICIENCY: return "EFFICIENCY";
    case ENCH_UNBREAKING: return "UNBREAKING";
    case ENCH_SHARPNESS:  return "SHARPNESS";
    default:              return "";
    }
}
