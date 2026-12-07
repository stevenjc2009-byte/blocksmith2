#ifndef BREED_H
#define BREED_H

#include <stdbool.h>
#include <stdint.h>

#include "creature.h"
#include "world.h"

/* PLAY-6: the farm animals (a pig, cow, sheep or chicken: breed_farm())
 * breed, grow up, and a sheep's wool is dyed, shorn and grows back. Pure C,
 * no 3DS calls, so the PC tests run it; survive_breed.c is the glue, in a
 * single-player world only (on a server the animals are the server's).
 *
 * L with an animal's food (breed_eats(): wheat for a cow or sheep, a carrot
 * or potato for a pig, seeds for a chicken, as Minecraft's) on a grown one
 * that is not resting puts it in love for BREED_LOVE_TIME seconds; the food
 * is spent. Two of a kind in love within BREED_RANGE blocks walk to each
 * other, and once within BREED_MEET make a baby between them (if there is
 * room among the CREATURE_MAX: else none) and rest BREED_REST_TIME seconds.
 * A baby is drawn BREED_BABY_SCALE the size, cannot breed, drops nothing
 * when killed, and grows up in BREED_GROW_TIME seconds; its food fed to it
 * takes BREED_GROW_FED of that off. A lamb's wool is one parent's colour.
 *
 * A dye (dye.h) used on a sheep of another colour dyes its wool (the dye
 * spent). A shorn sheep (ITM-1's shears) grows its wool back while it
 * stands on grass, one in BREED_REGROW_MEAN seconds on average, by its own
 * random numbers. A killed sheep drops its wool's colour, a shorn one none.
 *
 * Saved (save_creatures.h, version 3): the wool, shorn, and how long a baby
 * has to grow in BREED_GROW_STEP steps; love and rest are not, as harm is not. */

#define BREED_LOVE_TIME 30.0f   /* seconds a fed one looks for a mate */
#define BREED_REST_TIME 300.0f  /* seconds before a parent breeds again (Minecraft's 5 minutes) */
#define BREED_GROW_TIME 1200.0f /* seconds a baby takes to grow up (Minecraft's 20 minutes) */
#define BREED_GROW_FED 0.1f     /* of BREED_GROW_TIME its food takes off a baby */
#define BREED_GROW_STEP 5.0f    /* seconds a saved step of growing is */
#define BREED_GROW_SAVED ((int)(BREED_GROW_TIME / BREED_GROW_STEP)) /* the most a save holds: 240 */
#define BREED_RANGE 8.0f        /* blocks a mate in love is looked for */
#define BREED_MEET 1.2f         /* blocks apart the two make their baby */
#define BREED_BABY_SCALE 0.5f   /* a baby's size */
#define BREED_REGROW_MEAN 60.0f /* seconds a shorn sheep on grass takes, on average */

_Static_assert(BREED_GROW_SAVED <= 255, "a byte holds it");

enum { BREED_FED_NONE, BREED_FED_LOVE, BREED_FED_GROW };

/* Is kind a farm animal: a pig, cow, sheep or chicken? */
bool breed_farm(int kind);

/* Does kind breed on id? */
bool breed_eats(int kind, int id);

/* Is c a baby? */
bool breed_baby(const Creature *c);

/* c fed id: BREED_FED_LOVE (a grown one, not resting nor in love already,
 * now in love), BREED_FED_GROW (a baby, nearer grown), else BREED_FED_NONE
 * and nothing changed. */
int breed_feed(Creature *c, int id);

/* c dyed with id: true if c is a sheep and id a dye of another colour than
 * its wool's (now its wool's). */
bool breed_dye(Creature *c, int id);

/* Every farm animal's love, rest and growing on by dt seconds, a shorn
 * sheep's wool maybe back, those in love walking to a mate and making a
 * baby. Returns how many babies were made. */
int breed_step(Creatures *cs, const World *w, float dt);

/* The size c is drawn: BREED_BABY_SCALE for a baby, else 1. */
float breed_scale(const Creature *c);

/* A sheep's wool (BLOCK_WOOL_WHITE + its colour), BLOCK_AIR for a shorn
 * one or any other kind. */
int breed_wool(const Creature *c);

/* What else a killed c drops, and how many (creature_extra(), but a sheep's
 * wool its colour, none from a shorn sheep or a baby): roll as there. */
int breed_extra(const Creature *c);
int breed_extra_count(const Creature *c, uint32_t roll);

/* The farm bytes of c as save_creatures.h packs them (0, 0 for a grown one
 * with white wool), and back: flags bit 3 marks them, bit 1 shorn, the
 * wool in the high 4 bits; grow in BREED_GROW_STEP steps, rounded up. */
void breed_pack(const Creature *c, unsigned char out[2]);
bool breed_bytes_ok(int kind, unsigned flags, unsigned grow);
void breed_unpack(Creature *c, unsigned flags, unsigned grow);

#endif
