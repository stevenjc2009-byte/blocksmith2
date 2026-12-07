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
 * Each falls at CREATURE_GRAVITY (no faster than creature_fall_max(): a
 * chicken flaps, row 6-01h, so falls slowly), stops against the side or bottom of a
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
 * out onto the shore.
 *
 * Row 6-01d: R hits one (creature_ray(), creature_hit()): it flashes red
 * for CREATURE_HURT_TIME, is knocked back away from the player, and takes
 * no more hits till the flash is over. A pig takes CREATURE_PIG_HEALTH,
 * a cow CREATURE_COW_HEALTH, a sheep CREATURE_SHEEP_HEALTH, a chicken
 * CREATURE_CHICKEN_HEALTH;
 * a hand does CREATURE_HAND_DAMAGE a hit, a wood tool
 * CREATURE_WOOD_DAMAGE, a stone one CREATURE_STONE_DAMAGE. Its health is
 * not saved: one read back from creatures.dat is whole again. */

enum {
    CREATURE_PIG, CREATURE_COW, CREATURE_SHEEP, CREATURE_CHICKEN, /* cow 6-01f, sheep 6-01g, chicken 6-01h */
    CREATURE_GHOUL, CREATURE_CRAWLER, /* row 6-02: the monsters */
    CREATURE_SQUID, /* sq-: after the monsters, so no saved kind moves (creature_squid.h) */
    CREATURE_WOLF, CREATURE_CAT, /* pets- (row 9-18): tamed with a bone / raw fish, follow and sit (pet.h) */
    CREATURE_VILLAGER, /* vil- (row 9-19): lives in a village, trades (vill.h); after the cat, so no saved kind moves */
    CREATURE_BRUTE, /* PLAY-10 (boss.h): the underworld's boss, a monster; last, so no saved kind moves */
    CREATURE_HORSE, CREATURE_RABBIT, CREATURE_FISH, /* WORLD-5 (wild.h): animals, after the brute */
    CREATURE_KINDS
};

/* Row 6-02: the kinds before this are animals, made with the land
 * (creature_group()) and saved (save_creatures.h); the monsters from here
 * up to the squid come in the dark and are never saved. sq-: the squid
 * (CREATURE_SQUID, after them) is an animal too, made in the water near
 * the player (creature_squids_keep()) and saved (creature_animal()). */
#define CREATURE_ANIMALS CREATURE_GHOUL

/* sq-: is kind an animal (a land one, or the squid): saved, never a monster? */
#define creature_animal(kind)     (((kind) >= 0 && (kind) < CREATURE_ANIMALS) || ((kind) >= CREATURE_SQUID && (kind) < CREATURE_BRUTE) ||                                    ((kind) > CREATURE_BRUTE && (kind) < CREATURE_KINDS)) /* WORLD-5: horse, rabbit, fish */

#define CREATURE_MAX 512
#define CREATURE_GROUP_ONE_IN 8
#define CREATURE_GROUP_MIN 2
#define CREATURE_GROUP_MAX 4
#define CREATURE_GROUP_SPREAD 3    /* blocks either way from the group's column */
#define CREATURE_GRAVITY 28.0f     /* blocks a second, each second, as the player */
#define CREATURE_FALL_MAX 40.0f    /* fastest fall, blocks a second */
#define CREATURE_CHICKEN_FALL_MAX 2.0f /* row 6-01h: a chicken flaps down slowly */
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
#define CREATURE_PIG_HEALTH 10     /* row 6-01d: what it takes to kill one */
#define CREATURE_COW_HEALTH 10     /* row 6-01f */
#define CREATURE_SHEEP_HEALTH 8    /* row 6-01g */
#define CREATURE_CHICKEN_HEALTH 4  /* row 6-01h */
#define CREATURE_GHOUL_HEALTH 12   /* row 6-02 */
#define CREATURE_CRAWLER_HEALTH 8
#define CREATURE_HAND_DAMAGE 2     /* a hit with a hand, a block or an item: 5 kill a pig */
#define CREATURE_WOOD_DAMAGE 3     /* with a wood tool: 4 */
#define CREATURE_STONE_DAMAGE 4    /* with a stone tool: 3 */
/* swd- group: Minecraft Java's sword attack damage, in the same points as
 * the healths above (Minecraft's own: a pig's 10), so as it is. */
#define CREATURE_WOOD_SWORD_DAMAGE 4  /* a wood sword: 3 kill a pig */
#define CREATURE_STONE_SWORD_DAMAGE 5 /* a stone one: 2 */
#define CREATURE_IRON_SWORD_DAMAGE 6    /* row 9-08: iron: 2 kill a pig */
#define CREATURE_GOLD_SWORD_DAMAGE 4    /* gold: as wood, 3 */
#define CREATURE_DIAMOND_SWORD_DAMAGE 7 /* diamond: 2 */
#define CREATURE_HURT_TIME 0.5f    /* seconds it flashes red and takes no hit */
#define CREATURE_KNOCK_SPEED 5.0f  /* blocks a second it is knocked back */
#define CREATURE_KNOCK_UP 4.0f     /* and up */
#define CREATURE_HURT_TINT 0.4f    /* green and blue kept while it flashes red */
#define CREATURE_MEAT_MAX 3        /* a pig drops 1 to this many raw pork */

typedef struct { /* PLAY-6 (breed.h): a pig's, cow's, sheep's or chicken's */
    float grow, love, rest; /* seconds: a baby's growing (saved), in love, resting */
    uint8_t wool;           /* a sheep's wool, 0..15 in the wool's order (saved) */
    bool shorn;             /* a sheep with its wool off (saved) */
} CreatureFarm;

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
    int harm;            /* row 6-01d: damage taken so far */
    int half;            /* 0 or 1: a half point of harm still owed (Sharpness); not saved, as harm is not */
    float hurt;          /* seconds left of its red flash */
    float speed;         /* row 6-02c: blocks a second it walks while it chases; 0 wanders */
    float strike;        /* row 6-02c: seconds before a monster can hit again */
    float rise;          /* sq-: blocks a second a squid swims up (down if less than 0) */
    float dry;           /* sq-: seconds a squid has been out of water */
    bool afloat;         /* sq-: a squid in water: no gravity (creatures_step()) */
    uint8_t pet;         /* pets-: CREATURE_PET_* bits of a wolf or cat (pet.h); saved */
    uint8_t collar;      /* pets-: its collar's dye, 0..15 in the wool's order; saved (vil-: a villager's job) */
    uint8_t owner;       /* pets-: the player (0..15) it follows; saved (vil-: a villager's house, vill.h) */
    int16_t foe;         /* pets-: 1 + the index of the monster a wolf is going for, 0 none; not saved */
    float burn;          /* PLAY-3: seconds it burns on (fire.h); not saved, as harm is not */
    CreatureFarm farm;   /* PLAY-6: breeding, growing, wool (breed.h) */
    bool saddled;        /* WORLD-5: a horse with a saddle on (wild.h); saved */
    bool ridden;         /* WORLD-5: a horse a player sits on: it does not choose its own way; not saved */
} Creature;

#define CREATURE_PET_TAMED 1   /* pets-: it has an owner */
#define CREATURE_PET_SITTING 2 /* pets-: and stays where it is till told to stand */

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
    unsigned squid_turn; /* sq-fix: creature_squids_keep() calls since creatures_init() */
    unsigned pet_turn;   /* pets-: pets_keep() calls since creatures_init() */
    unsigned vill_turn;  /* vil-: vills_keep() calls since creatures_init() */
    unsigned fish_turn;  /* WORLD-5: wild_fish_keep() calls since creatures_init() */
    float vill_job_t;    /* vil-: seconds to the next vills_assign() */
    int16_t owner_foe;   /* pets-: 1 + the index of the monster that last hit the player, 0 none */
} Creatures;

/* Half the width and depth of kind's body, and its height, blocks. */
float creature_half(int kind);
float creature_height(int kind);

/* The fastest kind falls, blocks a second: CREATURE_FALL_MAX, a chicken
 * CREATURE_CHICKEN_FALL_MAX (row 6-01h). */
float creature_fall_max(int kind);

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

/* sq-: a place for a new one at (x, z): an empty one, else the one
 * farthest from there whose chunk is not loaded, else NULL. */
Creature *creatures_room(Creatures *cs, const World *w, float x, float z);

/* Row 6-01d (creature_hit.c). What it takes to kill one of kind (0 for a
 * kind there is not). */
int creature_health(int kind);

/* The damage a hit does with id in the hand (a hotbar slot's id). */
int creature_damage(int id);
/* The same in half points (Sharpness adds 1, 1.5, 2); creature_damage() rounds it down. */
int creature_damage_half(int id);

/* The nearest live animal whose body the ray from (ox, oy, oz) along
 * (dx, dy, dz) (any length but zero) meets within reach blocks: its index
 * in cs->c, *dist the blocks to where it met it; -1 if none. */
int creature_ray(const Creatures *cs, float ox, float oy, float oz, float dx, float dy, float dz,
                 float reach, float *dist);

enum { CREATURE_HIT_NONE, CREATURE_HIT_HURT, CREATURE_HIT_KILLED };

/* Hit animal i for damage, from the way (dx, dz) (the player's facing on
 * the ground, any length): CREATURE_HIT_NONE if it is not live or still
 * flashing from the last hit; else it flashes, is knocked back along
 * (dx, dz) and CREATURE_HIT_HURT, or, its damage reaching its health,
 * it is gone and CREATURE_HIT_KILLED. */
int creature_hit(Creatures *cs, int i, int damage, float dx, float dz);
/* The same with the damage in half points; an odd one leaves c->half to join the next hit. */
int creature_hit_half(Creatures *cs, int i, int half, float dx, float dz);

/* What a dead one of kind drops (ITEM_RAW_PORK for a pig, ITEM_RAW_BEEF
 * for a cow, ITEM_RAW_MUTTON for a sheep, ITEM_RAW_CHICKEN for a chicken;
 * BLOCK_AIR for
 * a kind there is not), and how many: 1 to CREATURE_MEAT_MAX, from roll
 * (any number: its random numbers). */
int creature_meat(int kind);
int creature_meat_count(uint32_t roll);

/* itm- group: what else a dead one of kind drops, as Minecraft's: a sheep
 * one white wool (BLOCK_WOOL_WHITE), a cow 0 to CREATURE_LEATHER_MAX
 * leather (ITEM_LEATHER), a chicken (PLAY-2) 0 to 2 feathers (ITEM_FEATHER); BLOCK_AIR for the rest. And how many, from roll
 * (its random numbers, as creature_meat_count()): 0 for the rest. */
#define CREATURE_LEATHER_MAX 2
int creature_extra(int kind);
int creature_extra_count(int kind, uint32_t roll);

#endif
