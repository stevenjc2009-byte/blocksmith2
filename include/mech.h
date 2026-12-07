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

#define MECH_VARIETY 3        /* MECH-13: the last foods remembered */
#define MECH_SICK_S 30.0f     /* MECH-14: how long raw chicken makes the hunger run fast */
#define MECH_SICK_RATE 4.0f   /* MECH-14: ...this many times faster on top of the usual */
#define MECH_RAW_CHANCE 40    /* MECH-14: percent of raw chicken that makes you sick */
#define MECH_JUMP_S 1.0f      /* MECH-2: seconds of hunger a jump costs */
#define MECH_MINE_S 0.5f      /* MECH-2: ...a block mined */
#define MECH_FIGHT_S 1.0f     /* MECH-2: ...a hit on a creature */
#define MECH_SWIM_RATE 0.5f   /* MECH-2: swimming: this much extra hunger clock per second */
#define MECH_FALL_SPEED 3.0f  /* MECH-4: blocks a second downward that counts as a falling hit */
#define MECH_FALL_BONUS 2     /* MECH-4: half points more damage for a falling hit */
#define MECH_LOUD_SCALE 1.5f  /* MECH-7: monsters notice a sprinting or mining player this much farther */
#define MECH_QUIET_SCALE 0.5f /* MECH-7: ...a sneaking one this much nearer */
#define MECH_LOUD_S 2.0f      /* MECH-7: seconds a mined block keeps the noise up */

typedef struct {
    float grace;   /* seconds of safety left after a hit */
    float protect; /* seconds of safety left after a respawn */
    int recent[MECH_VARIETY]; /* MECH-13: item ids last eaten, newest first, 0 = none */
    float sick;    /* MECH-14: seconds of fast hunger left */
    uint32_t rng;  /* MECH-14: the dice */
    float exert;   /* MECH-2: seconds of hunger the player's work has earned, not yet taken */
    bool was_ground; /* the last frame stood on something (a jump is leaving it, rising) */
    bool falling;  /* MECH-4: in the air and dropping fast now */
    float loud;    /* MECH-7: seconds of mining noise left */
    bool running;  /* MECH-7: sprinting now */
    bool sneaking; /* MECH-7: sneaking now */
    bool rain;     /* MECH-16: it is raining (game_loop.c says so each frame) */
    bool has_death, was_dead; /* MECH-10: a death is on record; the last frame was dead */
    int death_x, death_y, death_z; /* MECH-10: the block the player last died in... */
    int death_dim;                 /* ...and the dimension (world.h dim) it was in */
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

/* MECH-13: eating `id` (item.h) that gives `food` points: a food eaten again
 * within the last MECH_VARIETY fills a point less for each time it is there
 * (never under 1); one not among them, after MECH_VARIETY foods that all
 * differ, fills a point more. Returns the points to give. */
int mech_food(const Mech *m, int id, int food);

/* MECH-13 and MECH-14: `id` was eaten: it joins the last foods, and raw
 * chicken, MECH_RAW_CHANCE in 100, makes the player sick (MECH_SICK_S). */
void mech_ate(Mech *m, int id);

/* MECH-14: does eating `id` risk a sickness (raw chicken)? */
bool mech_raw(int id);

/* MECH-2: `secs` of hunger earned by work (MECH_JUMP_S ..); taken by the
 * next mech_frame(). */
void mech_exert(Mech *m, float secs);

/* One frame of the player's body: dt seconds, the feet at height y with
 * vertical speed vy, standing or not, in water or not. The safety windows
 * run down (mech_step()); in a survival world the hunger clock gets what
 * work (mech_exert(), a jump, swimming) and sickness have earned, over
 * what survival_step() already keeps (survival_tire()). */
void mech_frame(Mech *m, Survival *s, const GameRules *r, float vy, bool on_ground, bool in_water,
                float dt);

/* MECH-7: monsters notice noise. This frame the player is sprinting or
 * sneaking (set every frame); mech_mined() is a block mined (loud for
 * MECH_LOUD_S). mech_chase_scale() is what MONSTER_CHASE is multiplied by:
 * MECH_LOUD_SCALE while sprinting or just after mining, then MECH_QUIET_SCALE
 * more when sneaking (mining while sneaking: back to 1). A server keeps its
 * Mech at rest, so it is 1 there. */
void mech_noise(Mech *m, bool running, bool sneaking);
void mech_mined(Mech *m);
float mech_chase_scale(const Mech *m);

/* MECH-16: it is raining (or not): fishing reads it (fish_bite_scale()). */
void mech_rain(Mech *m, bool raining);

/* MECH-10: each frame, dead or not, with the feet at (x, y, z): the first frame
 * of a death writes down the block they were in (the map marks it, the death
 * screen says it, the map marks it only in dimension `dim`, where it was); it
 * stays after respawning, till the next death. */
void mech_death_watch(Mech *m, bool dead, int dim, float x, float y, float z);

#endif
