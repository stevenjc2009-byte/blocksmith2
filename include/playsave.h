#ifndef PLAYSAVE_H
#define PLAYSAVE_H

#include <stdint.h>

#include "bag.h"
#include "camera.h"
#include "craft.h"
#include "gamemode.h"
#include "hotbar.h"
#include "player.h"
#include "save.h"
#include "survival.h"
#include "weather.h"

/* The game being played, the parts of it world.dat keeps, gathered into a
 * SaveInfo to save and put back from one read (row 5-02: moved out of
 * main.c, 400-line rule, when the bag came). Pure C, no 3DS calls, so the
 * PC tests can run it. */

typedef struct {
    Player *player;
    Camera *cam;
    Hotbar *hotbar;
    Bag *bag;
    float *daytime; /* the time of day (sky.h) */
    Weather *weather;
    GameRules *rules;
    Survival *survival; /* health and food (row 5-04) */
    const Craft *craft; /* the crafting grid (row 5-06), or 0 (NULL) for none */
} PlayParts;

/* world.dat as the game stands: the world's seed, where the player stands
 * and looks, the hotbar, the time of day, the weather, the game mode and
 * death rule, the bag, and health, food and the hunger clock. The crafting
 * grid is not kept: its items go in as if given back (craft_fold()); any
 * with no room are lost. */
void playsave_gather(const PlayParts *pp, uint32_t seed, SaveInfo *info);

/* Put a world.dat read back into the parts: the player where it stood,
 * still (falling from there), the camera looking where it looked (kept in
 * range), the time of day, the weather and the bag (shut, nothing held,
 * water taken out), health, food and the hunger clock (a fall counted
 * from where it stands, survival.h). The hotbar of a world.dat of version 5 on comes back
 * as it was (hotbar_set()); an older one's gets a torch and sand
 * (hotbar_load()), as before the bag, where they could not have gone. The
 * game mode is left to the caller, which needs it before the world is
 * made. */
void playsave_restore(const PlayParts *pp, const SaveInfo *info);

#endif
