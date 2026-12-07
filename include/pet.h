#ifndef PET_H
#define PET_H

#include <stdbool.h>
#include <stdint.h>

#include "creature.h"
#include "world.h"

/* pets- group (roadmap row 9-18): the wolf and the cat (CREATURE_WOLF,
 * CREATURE_CAT, creature.h), as Minecraft Java's, in this game's own
 * style. Plain C, no 3DS calls, so the PC tests run it; survive_pet.c
 * does the L press and the particles.
 *
 * Wild wolves come in small packs (PET_PACK_MIN to PET_PACK_MAX) in forest
 * and taiga biomes, one chunk in PET_WOLF_ONE_IN; a cat or two (PET_CAT_MIN
 * to PET_CAT_MAX) stands about the middle of each village. Both are made
 * near the player as the squid are (pets_keep(): a ring of chunks, one a
 * frame, never in the player's nose, a group not made where one still
 * stands), never more than PET_WILD_MAX wild at once; a wild one farther
 * than PET_FAR from the player goes. They wander as the other animals do.
 *
 * Taming (pet_use()): L with a bone (ITEM_BONE: a ghoul drops 0 to 2) on a
 * wolf, or raw fish (ITEM_RAW_FISH) on a cat, spends it and, one time in
 * PET_TAME_ONE_IN by the pet's own random numbers, tames it: hearts. Else
 * smoke. A tamed one has an owner (the player's number), a collar of
 * PET_COLLAR_DEFAULT (red) and is saved (save_creatures.h), never given up
 * when a place is wanted (creatures_room()). L with an empty hand on its
 * owner's tamed pet makes it sit, and stand again.
 *
 * Each step (pets_step(), before creatures_think()) a tamed one that is not
 * sitting follows its owner: it walks to him at PET_WALK_SPEED once more
 * than PET_FOLLOW_FAR blocks off, and wanders again when within
 * PET_FOLLOW_NEAR; farther than PET_TELEPORT_DIST, with the owner on the
 * ground, it is put on a free spot beside him. A wolf goes for the monster
 * that last hit its owner (Creatures.owner_foe) at PET_ATTACK_SPEED and
 * bites it for PET_WOLF_DAMAGE every PET_STRIKE_EVERY seconds. A cat never
 * attacks. A sitting one stays still. */

#define PET_WOLF_HEALTH 8
#define PET_CAT_HEALTH 10
#define PET_WOLF_ONE_IN 20       /* chunks with a pack, one in this many (if the biome fits) */
#define PET_PACK_MIN 2
#define PET_PACK_MAX 4
#define PET_CAT_MIN 1
#define PET_CAT_MAX 2
#define PET_WILD_MAX 8           /* wild wolves and cats together */
#define PET_RING 3               /* chunks each way round the player's the keeper looks at */
#define PET_MAKE_FAR 48.0f       /* blocks: a group's column from the player at most */
#define PET_NEAR 24.0f           /* ... and, after the first look round, at least */
#define PET_FAR 80.0f            /* a wild one farther goes */
#define PET_GROUP_ROOM 16.0f     /* a wild one this near a column: the group is there */
#define PET_TAME_ONE_IN 3
#define PET_COLLAR_DEFAULT 14    /* red, in the wool's order (BLOCK_WOOL_RED - BLOCK_WOOL_WHITE) */
#define PET_FOLLOW_FAR 5.0f
#define PET_FOLLOW_NEAR 2.5f
#define PET_TELEPORT_DIST 12.0f
#define PET_WALK_SPEED 2.6f      /* blocks a second */
#define PET_ATTACK_SPEED 3.4f
#define PET_WOLF_DAMAGE 4
#define PET_STRIKE_EVERY 0.8f
#define PET_BITE_REACH 0.4f      /* blocks past the two bodies' touching */
#define PET_CAT_SCARE 6.0f       /* MECH-29: a monster this near a tamed cat runs from it, no hit */
#define PET_OWNERS 16            /* owner numbers 0 .. 15 */

enum { PET_USE_NONE, PET_USE_FAILED, PET_USE_TAMED, PET_USE_SAT, PET_USE_STOOD };

/* Is kind a wolf or a cat; and is c tamed, sitting? */
bool pet_kind(int kind);
bool pet_tamed(const Creature *c);
bool pet_sitting(const Creature *c);

/* What tames kind (ITEM_BONE, ITEM_RAW_FISH); BLOCK_AIR for a kind that is no pet. */
int pet_tame_item(int kind);

/* One time in PET_TAME_ONE_IN, from c's own random numbers (it takes one). */
bool pet_roll(Creature *c);

/* L on c with held in the hand (a slot's id, BLOCK_AIR for none), by the
 * player owner: PET_USE_NONE (nothing happened: it is no pet, or held
 * does nothing), PET_USE_FAILED / PET_USE_TAMED (a bone or fish tried:
 * the caller spends it; tamed: owner, collar and PET_COLLAR_DEFAULT set),
 * PET_USE_SAT / PET_USE_STOOD (an empty hand on its owner's tamed pet). */
int pet_use(Creature *c, int held, int owner);

/* dt seconds of following, sitting and biting for the pets of player owner,
 * whose feet are at (px, py, pz), on the ground or not (before
 * creatures_think()). Clears cs->owner_foe. */
void pets_step(Creatures *cs, const World *w, int owner, float px, float py, float pz, bool on_ground,
               float dt);

/* MECH-29: is a tamed cat (sitting or not) within PET_CAT_SCARE blocks across
 * the ground of (x, z)? If so *ax, *az is the way from the nearest one to
 * (x, z), the way to run. */
bool pet_cat_scares(const Creatures *cs, float x, float z, float *ax, float *az);

/* How many wild (not tamed) pets there are. */
int pets_wild(const Creatures *cs);

/* The pack of wild wolves of chunk (cx, cz) for a world of seed: how many
 * (0, or PET_PACK_MIN to PET_PACK_MAX), and the column (*mx, *mz) it
 * stands round (4 to 11 blocks into the chunk each way). The biome is
 * not looked at here. */
int pet_wolf_group(uint32_t seed, int cx, int cz, int *mx, int *mz);

/* Do wolves live in biome (a BIOME_*): the forests and the taiga? */
bool pet_wolf_biome(int biome);

/* A standing place at column (x, z) of w: the top block (plants skipped)
 * solid, not leaves or water, with two cells of air over it; with grass,
 * that block grass or snowy grass. *y is where the feet go. */
bool pet_spot(const World *w, int x, int z, bool grass, float *y);

/* Keep wild pets near the player at (px, pz), once a frame: those wild ones
 * farther than PET_FAR go; then one chunk of the (2 * PET_RING + 1) square
 * round the player's, in turn, makes its wolf pack or its village's cats if
 * it is loaded, has them, they are within PET_MAKE_FAR (and, after the
 * first look round, PET_NEAR or more away), none stands within
 * PET_GROUP_ROOM and fewer than PET_WILD_MAX are wild. Returns how many were
 * made. */
int pets_keep(Creatures *cs, const World *w, float px, float pz);

/* pets_keep() without the going: only the making (mp-: a server, whose
 * wild ones go only when far from every player, srv_mob.c). */
int pets_near(Creatures *cs, const World *w, float px, float pz);

#endif
