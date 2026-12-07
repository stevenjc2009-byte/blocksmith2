#ifndef MECH_H
#define MECH_H

#include <stdbool.h>
#include <stdint.h>

#include "gamemode.h"
#include "survival.h"

/* The v0.4.0 mechanics picks (MECH-n), the ones that are small rules over
 * the survival state. Each part says which pick it is. The state is the
 * game's own (mech_live(), as stats_live()), not saved: every one of these
 * windows is seconds long. Pure C, no 3DS calls, so the PC tests run it. */

#define MECH_GRACE_S 0.5f   /* MECH-30: no second hit this soon after a hit */
#define MECH_PROTECT_S 5.0f /* MECH-30: no hit at all this soon after a respawn */

typedef struct {
    float grace;   /* seconds of safety left after a hit */
    float protect; /* seconds of safety left after a respawn */
} Mech;

/* Nothing running. */
void mech_init(Mech *m);

/* The game's own, the open world's (mech_init() it at a world's start). */
Mech *mech_live(void);

/* dt seconds on: the safety windows run down. */
void mech_step(Mech *m, float dt);

/* MECH-30: a monster's hit of `halves` half hearts (survival_hurt(), after
 * armor). Nothing is taken inside a window; a hit that lands starts the
 * MECH_GRACE_S window. Falls, fire and drowning do not come through here.
 * Returns the half hearts taken. */
int mech_hit(Mech *m, Survival *s, const GameRules *r, int halves);

/* MECH-30: the player has just respawned: MECH_PROTECT_S of safety. */
void mech_respawned(Mech *m);

#endif
