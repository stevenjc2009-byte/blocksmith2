#ifndef SURVIVE_WORLD_H
#define SURVIVE_WORLD_H

#include <stdbool.h>

#include "arrow.h"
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
    Dropped other_drops; /* the world not entered's (survive_world_swap_drops()) */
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
/* Exchange the drops lying about with those of the other world (the rift
 * crossed): each world's wait, kept, while the player is in the other.
 * PLAY-3: every fire is put out, the player's too. */
void survive_world_swap_drops(void);

/* All of it as at a new world's start: before the world's files are read
 * in (savebg.h), or a server's game begins (game_net.h). */
void survive_world_reset(void);

#endif
