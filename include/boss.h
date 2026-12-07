#ifndef BOSS_H
#define BOSS_H

#include <stdbool.h>
#include <stdint.h>

#include "creature.h"
#include "dropped.h"
#include "gamemode.h"
#include "world.h"

/* PLAY-10: a boss to hunt. In the underworld (under.h's UNDER_BELOW), in a
 * survival world with monsters on, when no brute is about, every
 * BOSS_EVERY seconds there boss_step() tries to make one (creature.h's
 * CREATURE_BRUTE): a ghoul BOSS_SCALE times the size, dark red, with
 * BOSS_HEALTH to wear down, that walks BOSS_SPEED and hits BOSS_HIT
 * (monster.c) - with up to BOSS_GUARDS ghouls beside it, guarding it. It
 * stands BOSS_NEAR to BOSS_FAR blocks from the player, across the ground,
 * on a floor with room for its whole body. It is a monster (monster.h):
 * chases, hits, goes when the player is far, is not saved (a world
 * loaded comes back without it; another is made in time).
 * Killed (boss_killed(), from use.c's settle() for a sword or an arrow),
 * it drops one rare ITEM_DARK_HEART, gives XP_KILL_BOSS and earns the BOSS
 * HUNTER achievement. Single player: a server never makes one. Pure C. */

#define BOSS_SCALE 1.8f  /* times a ghoul's size (creature.c, creature_model.c) */
#define BOSS_HEALTH 80   /* a ghoul takes 12 */
#define BOSS_SPEED 1.3f  /* blocks a second: slower than a ghoul (1.6) */
#define BOSS_HIT 6       /* half-hearts; a ghoul's is 3 */
#define BOSS_EVERY 60.0f /* seconds in the underworld with none about */
#define BOSS_NEAR 16
#define BOSS_FAR 24
#define BOSS_TRIES 24    /* places tried at once, before waiting again */
#define BOSS_GUARDS 2

typedef struct {
    float clock;  /* seconds waited with none about */
    uint32_t rng; /* where it is tried */
} Boss;

void boss_init(Boss *b, uint32_t seed);

/* Is a brute alive in cs? */
bool boss_about(const Creatures *cs);

/* dt seconds with the player at (px, py, pz) in w: makes the brute and its
 * guards when it is time (above). Returns how many were made (0, or 1 and
 * its guards). */
int boss_step(Boss *b, Creatures *cs, const World *w, const GameRules *r, bool monsters_on, float px, float py,
              float pz, float dt);

/* Creature c was killed: a brute in a survival world drops its dark heart
 * into d and earns the achievement. Nothing for any other kind. */
void boss_killed(Dropped *d, const Creature *c, const GameRules *r);

/* The game's: the boss clock of the open world. */
Boss *boss_live(void);

#endif
