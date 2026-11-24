#ifndef GAMEMODE_H
#define GAMEMODE_H

/* Each world's game mode and death rule (roadmap row 5-01, kickoff F-2 and
 * P-8): picked on the new-world screen (newworld.h), kept in world.dat
 * (save.h) and fixed once the world is made. What dying does under each
 * rule is row 5-04's; until then the rules are only kept. Pure C, no 3DS
 * calls, so the PC tests run it. */

typedef enum {
    GAMEMODE_SURVIVAL, /* the player can be hurt (rows 5-04 on) */
    GAMEMODE_CREATIVE, /* never hurt; no flying (kickoff C-6) */
    GAMEMODE_COUNT
} GameMode;

typedef enum {
    DEATH_NORMAL,
    DEATH_KEEP_ITEMS,
    DEATH_ONE_CHANCE,
    DEATH_COUNT
} DeathRule;

typedef struct {
    GameMode mode;
    DeathRule death; /* asked for survival only: a creative world's is DEATH_NORMAL */
} GameRules;

/* A new world's, until the player picks: survival, DEATH_NORMAL. */
void gamerules_new(GameRules *r);

/* The next mode / death rule, the last going round to the first (L and R
 * on the new-world screen). One that is no such thing gives the first. */
GameMode gamemode_next(GameMode m);
DeathRule death_next(DeathRule d);

/* The words shown for each: "SURVIVAL", "CREATIVE"; "NORMAL",
 * "KEEP ITEMS", "ONE CHANCE". "?" for no such mode or rule. */
const char *gamemode_word(GameMode m);
const char *death_word(DeathRule d);

/* The rules as a world is made with them: a creative world's death rule is
 * DEATH_NORMAL (it is never hurt, so none is asked); a survival world's is
 * as picked. */
void gamerules_settle(GameRules *r);

#endif
