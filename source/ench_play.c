#include "ench_play.h"

#include "block.h"
#include "enchant.h"

/* Fortune, Knockback and Looting (ench_play.h). */

static uint32_t mix(uint32_t h)
{
    h ^= h >> 16;
    h *= 0x7FEB352Du;
    h ^= h >> 15;
    h *= 0x846CA68Bu;
    h ^= h >> 16;
    return h;
}

/* Does block drop an item Fortune adds to? */
static int fortune_ore(int block)
{
    return block == BLOCK_COAL_ORE || block == BLOCK_DIAMOND_ORE || block == BLOCK_LAPIS_ORE ||
           block == BLOCK_RED_ORE || block == BLOCK_EMERALD_ORE;
}

int ench_fortune_count(int tool, int block, int n, uint32_t seed, int x, int y, int z)
{
    int l = ench_level(tool), extra;
    uint32_t h;

    if (ench_kind(tool) != ENCH_FORTUNE || !fortune_ore(block) || n <= 0)
        return n;
    h = mix(seed ^ (uint32_t)x * 0x9E3779B1u ^ (uint32_t)y * 0x85EBCA77u ^ (uint32_t)z * 0xC2B2AE3Du ^ 0xF0F7u);
    extra = (int)(h % (uint32_t)(l + 2)) - 1; /* Minecraft's: 0 for two of the l + 2 chances */
    return n * (1 + (extra > 0 ? extra : 0));
}

int ench_looting_extra(int weapon, uint32_t roll)
{
    if (ench_kind(weapon) != ENCH_LOOTING)
        return 0;
    return (int)(mix(roll ^ 0x1007u) % (uint32_t)(ench_level(weapon) + 1));
}

float ench_knockback(int weapon)
{
    return ench_kind(weapon) == ENCH_KNOCKBACK ? (float)ench_level(weapon) * ENCH_KNOCK_PER_LEVEL : 0.0f;
}
