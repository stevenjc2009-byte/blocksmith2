#ifndef SFXCUE_H
#define SFXCUE_H

#include <stdbool.h>
#include <stdint.h>

#include "creature.h"

/* Row 6-04c: when the sounds that come from moving play. A footstep each
 * SFXCUE_STRIDE blocks walked on the ground, by what the feet stand on
 * (sfx_material()); a splash on going into water (not on starting in it);
 * now and then a growl from the nearest monster within SFXCUE_GROWL_NEAR,
 * louder the nearer it is. A move of more than SFXCUE_JUMP blocks in one
 * frame is a respawn or a load, not a walk: no step, no splash. */

#define SFXCUE_STRIDE 1.7f      /* blocks walked a footstep */
#define SFXCUE_JUMP 4.0f        /* further in a frame: not walking */
#define SFXCUE_GROWL_NEAR 16.0f /* blocks: monsters further off are not heard */
#define SFXCUE_GROWL_MIN 5.0f   /* seconds between growls, at least */
#define SFXCUE_GROWL_MAX 12.0f  /* and at most, a monster near all the while */

typedef struct {
    int id;       /* SFX_* */
    float volume; /* 0 .. 1 */
} SfxPlay;

typedef struct {
    bool have;      /* x, z and wet are from a frame before */
    float x, z;     /* the feet last frame */
    bool wet;       /* in water last frame */
    float walked;   /* blocks since the last footstep */
    float growl;    /* seconds before the next listen for a monster */
    uint32_t rng;
} SfxCue;

void sfxcue_init(SfxCue *c, uint32_t seed);

/* The player's feet at (x, z) this frame, on the ground or not, in water
 * or not, standing on block `below` (BLOCK_*). Writes what to play to out
 * (a splash, a footstep) and returns how many: 0 .. 2. */
int sfxcue_walk(SfxCue *c, float x, float z, bool on_ground, bool in_water, int below,
                SfxPlay out[2]);

/* dt seconds on, the player at (px, py, pz): true and *out set when the
 * nearest live monster in cs growls. */
bool sfxcue_growl(SfxCue *c, const Creatures *cs, float px, float py, float pz, float dt,
                  SfxPlay *out);

/* sq-: the sound a creature of `kind` makes when hit, `result` being what
 * creature_hit() said (CREATURE_HIT_*): a squid's own soft hurt or dying
 * sound, SFX_HIT for any other; -1 for none (a squid whose hit did not
 * count). */
int sfxcue_hit(int kind, int result);

/* sq-: does a hit on a creature of `kind` with that result squirt ink (a
 * squid, whenever the hit counted)? */
bool sfxcue_hit_ink(int kind, int result);

#endif
