#ifndef GAME_H
#define GAME_H

#include <3ds.h>
#include <stdbool.h>
#include <stdint.h>

#include "bag.h"
#include "blocktex.h"
#include "bottom.h"
#include "camera.h"
#include "craft.h"
#include "farm.h"
#include "fps.h"
#include "gamemode.h"
#include "hotbar.h"
#include "lidsave.h"
#include "maptab.h"
#include "mat4.h"
#include "picker.h"
#include "player.h"
#include "playsave.h"
#include "save.h"
#include "saveui.h"
#include "settings.h"
#include "survival.h"
#include "vauto.h"
#include "survive.h"
#include "circuit.h" /* circ-; and water_flow.h */
#include "weather.h"
#include "world.h"

/* The game, moved out of main.c (400-line rule, row 9-15): everything a
 * game holds, made once (game_boot()), then the start screens and a game
 * (game_play(): set up in game.c, its frames in game_loop.c), again after
 * a game on a server. 3DS calls, so not in the PC tests. */

typedef enum {
    GAME_EXIT,  /* START, or the system closing the game: quit */
    GAME_TITLE, /* a game on a server ended: the start screens again */
    GAME_FAIL   /* out of memory making the world: quit with 1 */
} GameEnd;

typedef struct {
    World world;
    uint32_t atlas[BLOCKTEX_TEXELS]; /* the hotbar's icons */
    Settings settings;
    SaveWorld save;
    bool saving;       /* save is open: the world has a folder */
    SaveSettings kept; /* settings.dat, as read or last written */
    SaveUiMessage msg; /* the save message, shown until msg_until */
    u64 msg_until;
    LidSave lid;       /* the lid closing or HOME saves the game */
    float daytime;     /* the time of day (sky.h) */
    Weather weather;   /* rain and snow (weather.h) */
    WaterFlow flow;    /* flowing water (row 4-04, water_flow.h) */
    Circuits circ;     /* circ-: circuits (circuit.h); offline only, like the water */
    GameRules rules;   /* the game mode and death rule (row 5-01, gamemode.h) */
    Bag bag;           /* the bag (row 5-02, bag.h) */
    Picker picker;     /* creative's block picker, in the bag's place (row 5-03) */
    Survival survival; /* health and food (row 5-04, survival.h) */
    Craft craft;       /* the crafting grid (row 5-06, craft.h) */
    Chest chest;       /* the chest open (row 5-09, chest.h) */
    FarmClock farm;    /* wheat growing (row 6-03c, farm.h) */
    MapTab map;        /* the MAP tab and where the player has been (row 7-04) */
    Camera cam;
    Player player;
    Hotbar hotbar;
    PlayParts live;
    BottomParts bp;
    SurviveParts sp;
    Mat4 proj;
    FpsCounter fps;
    VAuto vauto; /* IMP-1: the view steps taken down by itself (vauto.h) */
    u64 paced;
    bool net; /* row 9-15: on a server: nothing saved, its water, crops and animals */
} Game;

/* The screens, the GPU, the settings and the texture pack: false if the
 * GPU or the pack could not start (all let go again). */
bool game_boot(Game *g);
/* The start screens, then the game chosen, to its end. */
GameEnd game_play(Game *g);
/* Let go of it all, at the very end. */
void game_exit(void);

/* For game_loop.c (game.c): */
/* The frames, till the game ends. */
GameEnd game_loop(Game *g);
/* Save the game (world, world.dat, settings.dat), on the second thread
 * with bg: false if not all written, or (bg) the last still to collect. */
bool game_save(Game *g, bool bg);
/* Show how a save went, for SAVEUI_MSG_MS. */
void game_show_saved(Game *g, bool ok);
/* IMP-1: the "VIEW LOWERED" message in the same place, or (up)
 * "VIEW RAISED". */
void game_show_view(Game *g, bool up);

#endif
