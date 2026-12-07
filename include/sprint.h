#ifndef SPRINT_H
#define SPRINT_H

#include <stdbool.h>

#include "survival.h"

/* PLAY-5: sprinting. Push the Circle Pad forward, let go, and push it
 * forward again within SPRINT_TAP_S: the player runs SPRINT_SCALE times as
 * fast (Minecraft's 5.6 against 4.3 blocks a second) for as long as the pad
 * is held forward. It stops when the pad comes back under SPRINT_KEEP, when
 * the player sneaks, swims, rides or is dead, or when the food bar is
 * SPRINT_FOOD_MIN or less. While it lasts hunger comes SPRINT_HUNGER_X
 * times as fast. No button, so no keymap or settings change; nothing is
 * saved. Pure C, no 3DS calls, so the PC tests run it. */

#define SPRINT_SCALE 1.3f
#define SPRINT_TAP_S 0.35f    /* seconds from letting go to the second push */
#define SPRINT_PUSH 0.8f      /* the pad pushed forward this far (0 .. 1) is a tap */
#define SPRINT_KEEP 0.3f      /* and sprinting holds while it stays this far forward */
#define SPRINT_FOOD_MIN 6     /* sprint only with more food than this (halves, as survival.h) */
#define SPRINT_HUNGER_X 3.0f  /* hunger runs this many times as fast */

typedef struct {
    bool on;    /* sprinting now */
    bool held;  /* the pad was pushed (SPRINT_PUSH) last frame */
    float gap;  /* seconds left to push again; 0 none */
} Sprint;

/* Not sprinting, no tap waiting. */
void sprint_init(Sprint *s);

/* One frame of dt seconds. forward is the Circle Pad's push up, -1 .. 1;
 * can is false while sneaking, swimming, riding or dead. Returns whether
 * the player sprints this frame. */
bool sprint_step(Sprint *s, float forward, int food, bool can, float dt);

/* The walking velocity (*vx, *vz) of this frame: sprint_step(), then, if it
 * sprints, scaled by SPRINT_SCALE with the extra hunger (survival_tire())
 * taken from sv in a survival world. Returns whether it sprints. */
bool sprint_apply(Sprint *s, Survival *sv, const GameRules *r, float forward, bool can, float dt,
                  float *vx, float *vz);

#endif
