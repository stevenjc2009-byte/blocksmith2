#ifndef MONSTER_H
#define MONSTER_H

#include <stdbool.h>
#include <stdint.h>

#include "creature.h"
#include "gamemode.h"
#include "world.h"

/* Monsters come in the dark and fade in the sun (roadmap row 6-02b): the
 * kinds from CREATURE_ANIMALS up (creature.h), kept among the animals in
 * Creatures, moved and drawn as they are. Plain C, no 3DS calls, so the PC
 * tests run it; survive.c calls monsters_step() each frame.
 *
 * In a survival world, every MONSTER_TRY_EVERY seconds:
 *
 * - Each monster in a chunk not loaded, or farther than MONSTER_GONE
 *   blocks across the ground from the player, is gone. One standing under
 *   open sky by day (the sky's light MONSTER_DARK_SKY or more) is gone one
 *   time in MONSTER_FADE_ONE_IN.
 * - Then, while fewer than MONSTER_MAX are about, one try is made to make
 *   one: a column MONSTER_NEAR to MONSTER_FAR blocks across the ground from
 *   the player, any way, in a loaded chunk; a height within
 *   MONSTER_TRY_HEIGHT of the player's feet, and from there down at most
 *   MONSTER_TRY_HEIGHT cells to the first one standing on ground (a block
 *   that stops the player, not leaves) with two cells free of anything
 *   that stops the player and of water from there up. That cell must be
 *   dark (monster_dark()). A ghoul MONSTER_GHOUL_IN_THREE times in three,
 *   else a crawler, facing a random way. No try finds room if every place
 *   in Creatures is taken.
 *
 * In a creative world every monster is gone at once. Monsters are never
 * saved (save_creatures.h): a world opened again has none. */

#define MONSTER_MAX 8
/* PERF-2 (12-02): the most monsters about in a game played on an Old 3DS
 * (monsters_cap_for()). Each live monster is walked, chased and drawn every
 * frame, the dearest of the creatures; 5 is five eighths of a New 3DS's 8
 * (and of a server's), so a night is still crowded, with a third fewer to
 * pay for. A guess from the work, not a measurement (no 3DS to time on). */
#define MONSTER_MAX_OLD 5
#define MONSTER_TRY_EVERY 1.0f   /* seconds */
#define MONSTER_NEAR 16          /* blocks across the ground from the player */
#define MONSTER_FAR 32
#define MONSTER_TRY_HEIGHT 16
#define MONSTER_GONE 56.0f
#define MONSTER_DARK_SKY 0.6f    /* the sky's light under this is night (sky.h: 0.35 .. 1) */
#define MONSTER_TORCH_SAFE 8     /* torch light this or more keeps them away (light.h: 0 .. 14) */
#define MONSTER_FADE_ONE_IN 4
#define MONSTER_GHOUL_IN_THREE 2

/* Row 6-02c: a monster within MONSTER_CHASE blocks across the ground of a
 * live player in a survival world, and MONSTER_CHASE_UP up or down, walks
 * straight at them (creature_walk.c), a ghoul at MONSTER_GHOUL_SPEED, a
 * crawler at MONSTER_CRAWLER_SPEED; at an edge or a wall too high it
 * waits. Farther, it stops and wanders again. One whose body is within
 * MONSTER_REACH of the player's (side to side, and overlapping up and
 * down) stops and hits: a ghoul MONSTER_GHOUL_HIT half hearts, a crawler
 * MONSTER_CRAWLER_HIT, then not again for MONSTER_HIT_EVERY seconds.
 * survive.c takes them from health (survival_hurt()) and bumps the player
 * up MONSTER_KNOCK_UP. */
#define MONSTER_CHASE 16.0f
#define MONSTER_CHASE_UP 6.0f
#define MONSTER_GHOUL_SPEED 1.6f   /* blocks a second (an animal walks 1.2) */
#define MONSTER_CRAWLER_SPEED 2.6f
#define MONSTER_REACH 0.3f
#define MONSTER_GHOUL_HIT 3
#define MONSTER_CRAWLER_HIT 2
#define MONSTER_HIT_EVERY 1.0f
#define MONSTER_KNOCK_UP 5.0f

typedef struct {
    float clock;  /* seconds since the last try */
    uint32_t rng; /* the tries' own random numbers */
    int cap;      /* no new monster while this many or more are about; MONSTER_MAX from monsters_init() */
} Monsters;

/* The cap for a New 3DS (true) or an Old 3DS (false). Only a game on a
 * 3DS asks (survive.c); a server and the tests keep MONSTER_MAX. Monsters
 * are never saved and never sent whole, so a lower cap loses no creature:
 * monsters already about (a cap that came down) stay until they fade. */
int monsters_cap_for(bool new3ds);

/* No try made yet; random numbers from seed. */
void monsters_init(Monsters *m, uint32_t seed);

/* Is kind a monster? */
bool monster_is(int kind);

/* How many monsters there are now. */
int monsters_live(const Creatures *cs);

/* Is there open sky over cell (x, y, z): nothing above it but air, water,
 * glass, torches, plants and leaves? */
bool monster_open_sky(const World *w, int x, int y, int z);

/* Is cell (x, y, z) dark enough for a monster: under open sky only when
 * sky_light is under MONSTER_DARK_SKY, under a block at any time; and its
 * torch light (light_world_level()) under MONSTER_TORCH_SAFE either way? */
bool monster_dark(const World *w, int x, int y, int z, float sky_light);

/* dt seconds more for the monsters of cs in w, the player's feet at
 * (px, py, pz), the sky's light sky_light (SkyLook.light). Returns how
 * many were made (0 or 1). */
int monsters_step(Monsters *m, Creatures *cs, const World *w, const GameRules *r, float px, float py,
                  float pz, float sky_light, float dt);

/* Row 6-02c: dt seconds of chasing and hitting, before creatures_think();
 * the player's feet at (px, py, pz), alive or not. Returns the half hearts
 * of the hits made (0 for none). */
int monsters_hunt(Creatures *cs, const GameRules *r, bool alive, float px, float py, float pz, float dt);

#endif
