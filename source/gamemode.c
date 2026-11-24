#include "gamemode.h"

void gamerules_new(GameRules *r)
{
    r->mode = GAMEMODE_SURVIVAL;
    r->death = DEATH_NORMAL;
}

GameMode gamemode_next(GameMode m)
{
    if ((unsigned)m >= GAMEMODE_COUNT - 1u)
        return GAMEMODE_SURVIVAL;
    return (GameMode)(m + 1);
}

DeathRule death_next(DeathRule d)
{
    if ((unsigned)d >= DEATH_COUNT - 1u)
        return DEATH_NORMAL;
    return (DeathRule)(d + 1);
}

const char *gamemode_word(GameMode m)
{
    switch (m) {
    case GAMEMODE_SURVIVAL:
        return "SURVIVAL";
    case GAMEMODE_CREATIVE:
        return "CREATIVE";
    default:
        return "?";
    }
}

const char *death_word(DeathRule d)
{
    switch (d) {
    case DEATH_NORMAL:
        return "NORMAL";
    case DEATH_KEEP_ITEMS:
        return "KEEP ITEMS";
    case DEATH_ONE_CHANCE:
        return "ONE CHANCE";
    default:
        return "?";
    }
}

void gamerules_settle(GameRules *r)
{
    if (r->mode == GAMEMODE_CREATIVE)
        r->death = DEATH_NORMAL;
}
