#ifndef SURVIVAL_H
#define SURVIVAL_H

#include <stdbool.h>

#include "gamemode.h"

/* Health and hunger (roadmap row 5-04, kickoff P-2), for survival worlds
 * only: a creative world is never hurt and never hungry (row 5-01).
 *
 * Health and food are counted in halves, 0 to SURVIVAL_MAX: ten hearts and
 * ten food icons (hud.h). A fall of more than SURVIVAL_FALL_SAFE blocks
 * hurts one half heart for each block past it, rounded up, as in
 * Minecraft; landing in water hurts nothing. Food goes down one every
 * SURVIVAL_HUNGER_S seconds of play. While food is SURVIVAL_HEAL_FOOD or
 * more, health comes back one every SURVIVAL_TICK_S seconds; with no food
 * left it goes down one as often instead, never below one (starving does
 * not kill). Eating (item.h) gives food back. At health 0 the player is
 * dead: nothing more happens to them until they respawn (main.c, under the
 * world's death rule). Health running out (a fall or a hit) counts a
 * death in the world's stats (row 7-06, stats.h). Pure C, no 3DS calls,
 * so the PC tests run it. */

#define SURVIVAL_MAX 20
#define SURVIVAL_FALL_SAFE 3.0f /* blocks */
#define SURVIVAL_FALL_EASE 0.01f /* a fall within this of a whole block counts as it */
#define SURVIVAL_HUNGER_S 60.0f /* a full bar lasts 20 minutes: one day and night */
#define SURVIVAL_TICK_S 4.0f
#define SURVIVAL_HEAL_FOOD 18

typedef struct {
    int health; /* 0 .. SURVIVAL_MAX; 0 is dead */
    int food;   /* 0 .. SURVIVAL_MAX */
    float top;  /* the highest the feet have been since last on the ground or in water */
    float hunger; /* seconds toward the next food point lost */
    float tick;   /* seconds toward the next heal or starving hurt */
    bool bed;     /* row 5-10: a bed was slept in (bed.h): come back beside it */
    int bed_x, bed_y, bed_z; /* the half L was pressed on */
    int xp_level, xp_points; /* sto-: experience (xp.h) */
} Survival;

/* Full health and food, the feet at height y, no bed, no experience. */
void survival_init(Survival *s, float y);

/* After the player moved for dt seconds: their feet at height y, standing
 * on something or not, in water or not (player.h). In a survival world,
 * hurts them for a fall that has just landed, then lets hunger and healing
 * go on by dt. Returns the half hearts the fall took (0 for none). Does
 * nothing but follow the feet in a creative world or once dead. */
int survival_step(Survival *s, const GameRules *r, float y, bool on_ground, bool in_water, float dt);

/* Eat something giving `food` points: false, with nothing changed, if it
 * is no food, the food bar is full or the player is dead. */
bool survival_eat(Survival *s, int food);

/* Row 6-02c: a monster's hit of `halves` half hearts. In a creative world
 * or once dead nothing is taken. Returns the half hearts taken. */
int survival_hurt(Survival *s, const GameRules *r, int halves);

/* Is the player dead (health 0)? */
bool survival_dead(const Survival *s);

/* Respawning: full health and food again, the feet at height y; the bed
 * and the experience are kept (use.h takes the experience with the items). */
void survival_respawn(Survival *s, float y);

#endif
