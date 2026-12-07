#include "xp.h"

#include "block.h"
#include "monster.h"

int xp_need(int level)
{
    return 2 * level + 7;
}

void xp_add(Survival *s, int n)
{
    if (n <= 0)
        return;
    s->xp_points += n;
    while (s->xp_level < XP_LEVEL_MAX && s->xp_points >= xp_need(s->xp_level)) {
        s->xp_points -= xp_need(s->xp_level);
        s->xp_level++;
    }
    if (s->xp_level >= XP_LEVEL_MAX) {
        s->xp_level = XP_LEVEL_MAX;
        s->xp_points = 0;
    }
}

bool xp_spend(Survival *s, int levels)
{
    if (levels < 0 || s->xp_level < levels)
        return false;
    s->xp_level -= levels;
    if (s->xp_points >= xp_need(s->xp_level)) /* the bar was longer up there */
        s->xp_points = xp_need(s->xp_level) - 1;
    return true;
}

int xp_for_block(int block)
{
    switch (block) {
    case BLOCK_COAL_ORE:
    case BLOCK_IRON_ORE:
        return XP_ORE_COAL;
    case BLOCK_GOLD_ORE:
        return XP_ORE_GOLD;
    case BLOCK_DIAMOND_ORE:
        return XP_ORE_DIAMOND;
    case BLOCK_LAPIS_ORE: /* dye- */
        return XP_ORE_LAPIS;
    case BLOCK_RED_ORE: /* circ- */
        return XP_ORE_RED;
    case BLOCK_EMERALD_ORE: /* vil- */
        return XP_ORE_EMERALD;
    default:
        return 0;
    }
}

int xp_for_kill(int kind)
{
    if (kind == CREATURE_BRUTE)
        return XP_KILL_BOSS; /* PLAY-10 */
    return monster_is(kind) ? XP_KILL_MONSTER : XP_KILL_ANIMAL;
}

bool xp_ok(int level, int points)
{
    if (level < 0 || level > XP_LEVEL_MAX || points < 0)
        return false;
    return level == XP_LEVEL_MAX ? points == 0 : points < xp_need(level);
}

float xp_fill(const Survival *s)
{
    if (s->xp_level >= XP_LEVEL_MAX)
        return 1.0f;
    return (float)s->xp_points / (float)xp_need(s->xp_level);
}
