#ifndef SURVIVE_H
#define SURVIVE_H

#include <stdbool.h>
#include <stdint.h>

#include "bag.h"
#include "camera.h"
#include "gamemode.h"
#include "hotbar.h"
#include "player.h"
#include "survival.h"
#include "world.h"

/* The game's hands and health each frame (roadmap row 5-04), moved out of
 * main.c (400-line rule): R breaks (an apple may drop, use.h), L eats the
 * food in the chosen slot or else places its block, falls hurt and food
 * runs down (survival.h), and RESPAWN stands the player at the world's
 * spawn again. 3DS only (it calls hand.c and meshes.c); the rules it
 * follows are in survival.c, item.c and use.c, which the PC tests run. */

typedef struct {
    World *world;
    Camera *cam;
    Player *player;
    Hotbar *hotbar;
    Bag *bag;
    const GameRules *rules;
    Survival *survival;
} SurviveParts;

/* R and L, as pressed this frame (down: hidKeysDown()), the player alive.
 * False only if a rebuild ran out of memory. */
bool survive_hands(const SurviveParts *sp, uint32_t down);

/* Health and food over dt seconds, the player having moved. */
void survive_step(const SurviveParts *sp, float dt);

/* RESPAWN: the items gone or kept by the death rule, the chunks round the
 * world's spawn made (view: the view distance), the player stood there
 * with health and food full. False only if out of memory for a mesh. */
bool survive_respawn(const SurviveParts *sp, int view);

#endif
