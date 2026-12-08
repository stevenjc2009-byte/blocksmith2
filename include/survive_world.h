#ifndef SURVIVE_WORLD_H
#define SURVIVE_WORLD_H

#include <stdbool.h>

#include "arrow.h"
#include "dim.h"
#include "dropped.h"
#include "fish.h"
#include "fire.h"
#include "mine.h"

/* mp-: what one world's play leaves behind in survive.c and
 * survive_fish.c, kept here so a new world (or a server game) starts
 * clean: the drops lying about, the block half dug, a fishing line out,
 * lava's next burn and the cracks' light, and the stats and achievements
 * (a server game reads no stats.dat, so it would show the last world's).
 * Pure C, so the PC tests run it. */

#define SURVIVE_FISH_SEED 0xF15Bu

typedef struct {
    Dropped dropped;
    Dropped parked[DIM_COUNT]; /* DIM-5: each world not entered's, by dimension (survive_world_move_drops()) */
    Mine mine;
    Fish fish;
    Arrows arrows; /* PLAY-2: the bow's, in the air */
    Fires fires;   /* PLAY-3: the blocks burning (fire.h) */
    float burning, burn_wait; /* PLAY-3: the player's burn, to fire_player_burn() */
    float lava_wait; /* to lava's next burn (lava.h) */
    bool crack_lit;  /* the cracks' light worked out (survive.c) */
} SurviveWorld;

extern SurviveWorld g_survive_world;

/* PLAY-3: and puts out every fire, the player's too. */
/* The rift crossed from dimension from to to: the drops lying about wait,
 * kept, with from's, and to's that waited lie about again; each world's
 * wait while the player is anywhere else (DIM-5: one for each dimension,
 * not one other). PLAY-3: every fire is put out, the player's too. */
void survive_world_move_drops(int from, int to);

/* All of it as at a new world's start: before the world's files are read
 * in (savebg.h), or a server's game begins (game_net.h). */
void survive_world_reset(void);

#endif
