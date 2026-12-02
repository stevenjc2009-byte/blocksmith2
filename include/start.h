#ifndef START_H
#define START_H

#include <3ds.h>
#include <stdbool.h>
#include <stdint.h>

#include "fps.h"
#include "save.h"
#include "world.h"

/* How the game starts: the world list (worldlist.h) when worlds are saved,
 * else the new-world screen (newworld.h), until the player chooses. 3DS
 * calls, so not in the PC tests. */

typedef enum {
    START_QUIT, /* START, or the system closing the game */
    START_NEW,  /* a new world from the seed in *seed, with *rules */
    START_OPEN, /* the saved world numbered *world */
    START_JOIN  /* row 9-15: joined a server (game_net.h), its world to make */
} StartChoice;

/* The start screens, until the player chooses. kept is settings.dat as
 * read: the world played last is chosen in the list at first, and deleting
 * it sets kept->last to 0 and writes settings.dat. The top screen is the
 * title screen (row 7-01, title.h), its world made in backdrop (the game's
 * world, left holding the title's chunks: world_init() it). rules: the
 * new world's game mode and death rule (row 5-01, gamemode.h), survival
 * and NORMAL at first, as gamerules_settle() leaves them on START_NEW.
 * A game on a server that ended (joinscreen_left()) shows why first. */
StartChoice start_choose_world(uint32_t *seed, GameRules *rules, SaveSettings *kept, int *world,
                               FpsCounter *fps, u64 *paced, World *backdrop);

#endif
