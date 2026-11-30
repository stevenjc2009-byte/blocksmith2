#ifndef CREATURE_H
#define CREATURE_H

#include <stdbool.h>
#include <stdint.h>

#include "world.h"

/* Animals (roadmap row 6-01, kickoff P-1): pigs first; cows, sheep and
 * chickens follow. Plain C, no 3DS calls, so the PC tests run it;
 * survive.c moves and draws them (creature_mesh.h).
 *
 * They are made with the land (steve, 2026-11-24): the first time a chunk
 * is loaded, one chunk in CREATURE_GROUP_ONE_IN gets a group of
 * CREATURE_GROUP_MIN to CREATURE_GROUP_MAX of one kind round a column the
 * seed picks (creature_group()), each in the middle of a column whose top
 * is grass, standing on it, facing a way the seed picks; a column whose top
 * is anything else (sand, snow, leaves, water) gets none. Which chunks have
 * had theirs is remembered, so a chunk loaded again makes none: the ones it
 * made stay where they are. One in a chunk that is not loaded waits,
 * frozen, until it is.
 *
 * Each falls at CREATURE_GRAVITY, stops against the side or bottom of a
 * block that stops the player (player_solid()), lands on top of one, and
 * is pushed up out of a block put where it stands. Its torch light is
 * worked out as a drop's is (dropped.h).
 *
 * There is room for CREATURE_MAX at once. A new one with no room takes the
 * place of the one farthest from it whose chunk is not loaded, or is not
 * made if every one is in a loaded chunk. Up to CREATURE_REGIONS_MAX
 * squares of CREATURE_REGION x CREATURE_REGION chunks remember which of
 * their chunks have made theirs; past that a chunk counts as having made
 * them, and makes none.
 *
 * They wander (creatures_think(), creature_walk.c): each stands a while
 * or walks a while (CREATURE_THINK_MIN to CREATURE_THINK_MAX seconds, its
 * own random numbers choosing), walking a way it chooses at
 * CREATURE_WALK_SPEED once it has turned to face it. It hops up onto a
 * block in its way that has room above, and turns away from a higher one,
 * from a drop of more than CREATURE_DROP_MAX blocks, from water and from
 * land not loaded. In water it floats up to the top and swims, and hops
 * out onto the shore. */

enum { CREATURE_PIG, CREATURE_KINDS };

#define CREATURE_MAX 512
#define CREATURE_GROUP_ONE_IN 8
#define CREATURE_GROUP_MIN 2
#define CREATURE_GROUP_MAX 4
#define CREATURE_GROUP_SPREAD 3    /* blocks either way from the group's column */
#define CREATURE_GRAVITY 28.0f     /* blocks a second, each second, as the player */
#define CREATURE_FALL_MAX 40.0f    /* fastest fall, blocks a second */
#define CREATURE_LIGHT_REFRESH 2.0f /* seconds before its torch light is worked out again */
#define CREATURE_LIGHTS_A_STEP 4   /* torch lights worked out at most in one step */
#define CREATURE_REGION 32         /* chunks along a side of a remembered square */
#define CREATURE_REGIONS_MAX 256
#define CREATURE_THINK_MIN 2.0f    /* seconds it stands or walks before it chooses again */
#define CREATURE_THINK_MAX 6.0f
#define CREATURE_WALK_SPEED 1.2f   /* blocks a second */
#define CREATURE_SWIM_SPEED 0.8f
#define CREATURE_TURN_SPEED 4.0f   /* radians a second */
#define CREATURE_WALK_TURNED 0.6f  /* radians: walks once it faces this near its way */
#define CREATURE_LOOK_AHEAD 0.3f   /* blocks past its body it looks for an edge */
#define CREATURE_DROP_MAX 2        /* blocks it will step down; more is an edge */
#define CREATURE_HOP_SPEED 8.5f    /* blocks a second up: clears one block */
#define CREATURE_GRIP 10.0f        /* how fast it gets to the speed it wants, on land or in water */
#define CREATURE_AIR_GRIP 3.0f     /* and in the air */
#define CREATURE_FLOAT_UP 40.0f    /* water's push up, blocks a second each second */
#define CREATURE_FLOAT_RISE 2.0f   /* fastest it floats up */
#define CREATURE_SINK_MAX 3.0f     /* fastest it sinks in water */

typedef struct {
    bool live;
    int kind;            /* CREATURE_* */
    float x, y, z;       /* the middle of its feet */
    float yaw;           /* radians: faces (cos yaw, 0, sin yaw) */
    float vx, vy, vz;    /* blocks a second */
    float t;             /* torch light of its cell (mesh.h), -1 not worked out yet */
    int lit_at[3];       /* the cell t was worked out for */
    unsigned lit_edits;  /* the world's torch_edits then */
    float lit_age;       /* seconds since */
    uint32_t rng;        /* its own random numbers (creature_walk.c) */
    float think;         /* seconds before it chooses again */
    float aim;           /* radians: the way it walks */
    bool walking;        /* else it stands */
} Creature;

/* Which chunks of one square of CREATURE_REGION x CREATURE_REGION chunks
 * have made their animals: bit (z * CREATURE_REGION + x) for the chunk x, z
 * chunks from the square's low corner. */
typedef struct {
    int rx, rz; /* the square: chunks rx * CREATURE_REGION .. and rz * .. */
    uint8_t made[CREATURE_REGION * CREATURE_REGION / 8];
} CreatureRegion;

typedef struct {
    Creature c[CREATURE_MAX];
    CreatureRegion region[CREATURE_REGIONS_MAX];
    int regions;
    struct {
        int cx, cz;
        bool loaded;
    } seen[WORLD_SLOTS][WORLD_SLOTS]; /* each world slot as creatures_watch() last saw it */
    int lit_next; /* where the next step starts looking for a stale torch light */
} Creatures;

/* Half the width and depth of kind's body, and its height, blocks. */
float creature_half(int kind);
float creature_height(int kind);

/* No animals; no chunk has made any. */
void creatures_init(Creatures *cs);

/* The group of chunk (cx, cz) for a world of seed: how many (0, or
 * CREATURE_GROUP_MIN to CREATURE_GROUP_MAX), sets *kind and the column
 * (*mx, *mz) it stands round (4 to 11 blocks into the chunk each way). */
int creature_group(uint32_t seed, int cx, int cz, int *kind, int *mx, int *mz);

/* Has chunk (cx, cz) made its animals? */
bool creatures_made(const Creatures *cs, int cx, int cz);

/* Make chunk (cx, cz)'s animals in w, if it is loaded and has not made
 * them yet, and remember that it has. Returns how many were made. */
int creatures_make_chunk(Creatures *cs, const World *w, int cx, int cz);

/* Make the animals of every chunk loaded into w since the last call (or
 * creatures_init()). Returns how many were made. */
int creatures_watch(Creatures *cs, const World *w);

/* Move every animal in a loaded chunk on by dt seconds against the blocks
 * of w, and work out again the torch light of those that need it,
 * CREATURE_LIGHTS_A_STEP at most. */
void creatures_step(Creatures *cs, const World *w, float dt);

/* Every animal in a loaded chunk chooses, turns, sets the speed it wants,
 * hops and floats for the next dt seconds (before creatures_step()). */
void creatures_think(Creatures *cs, const World *w, float dt);

/* Would c's body, its feet's middle at (x, y, z), touch a block that stops
 * the player? */
bool creature_hits(const Creature *c, const World *w, float x, float y, float z);

/* How many animals there are now. */
int creatures_live(const Creatures *cs);

#endif
