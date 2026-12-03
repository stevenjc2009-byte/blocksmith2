#ifndef DROPPED_H
#define DROPPED_H

#include <stdbool.h>
#include <stdint.h>

#include "bag.h"
#include "camera.h"
#include "hotbar.h"
#include "mesh.h"
#include "mesh_pack.h"
#include "world.h"

/* Dropped items (roadmap row 5-05, kickoff P-4): a block broken in a
 * survival world pops out as a small spinning copy of itself (an item, such
 * as an apple, as a little picture that faces the camera) that falls to the
 * ground and waits there to be picked up. Walking into one puts it in the
 * hotbar or bag (item_give_n(), stacking); whatever does not fit stays on
 * the ground. Plain C, no 3DS calls, so the PC tests run it; survive.c
 * puts them on the screen.
 *
 * Each drop is one stack: an id (block.h or item.h) and a count. A new
 * drop joins a drop of the same id within DROPPED_MERGE blocks when the two
 * fit in one stack (STACK_MAX). A tool (row 5-08, tool.h) is a drop of its
 * own, never joined, its count the uses it has left. It pops out at DROPPED_POP_SPEED either
 * way sideways at random and DROPPED_HOP up, falls at DROPPED_GRAVITY,
 * stops against the side or bottom of a solid block, lands on the top of
 * one and slides to a stop, sinks slowly in water (DROPPED_SINK), and is
 * pushed up out of a block placed on it. One in a chunk that is not loaded
 * waits, frozen and not ageing, until it is. It can be picked up once it is
 * DROPPED_PICKUP_AFTER seconds old, within DROPPED_REACH blocks of the
 * player's middle sideways and from half a block under the feet to half a
 * block over the head, and is gone DROPPED_LIFE seconds after it dropped.
 *
 * There is room for DROPPED_MAX drops at once; a new one with no room left
 * first makes room by joining two equal drops near each other (dropped_room()),
 * else takes the place of the least valuable. Drops are not kept in world.dat: leaving
 * the world loses them. */

#define DROPPED_MAX 64
#define DROPPED_SIZE 0.25f        /* a block's copy, blocks across */
#define DROPPED_ITEM_SIZE 0.4f    /* an item's picture, blocks across */
#define DROPPED_GRAVITY 16.0f     /* blocks a second, each second */
#define DROPPED_FALL_MAX 40.0f    /* fastest fall, blocks a second */
#define DROPPED_SINK 0.5f         /* fastest sinking in water, blocks a second */
#define DROPPED_POP_SPEED 1.0f    /* sideways at most, either way, blocks a second */
#define DROPPED_HOP 2.5f          /* up, blocks a second */
#define DROPPED_GROUND_STOP 6.0f  /* on the ground: this share of the speed lost a second */
#define DROPPED_MERGE 1.0f        /* blocks */
#define DROPPED_PICKUP_AFTER 0.5f /* seconds */
#define DROPPED_REACH 1.3f        /* blocks, sideways */
#define DROPPED_LIFE 300.0f       /* seconds: five minutes, as in Minecraft */
#define DROPPED_SPIN 1.5f         /* radians a second */
#define DROPPED_BOB 0.1f          /* blocks it rises and falls over the ground */
#define DROPPED_BOB_SPEED 2.5f    /* radians a second */
#define DROPPED_LIGHT_REFRESH 2.0f /* seconds before its torch light is worked out again */
#define DROPPED_LIGHTS_A_STEP 4   /* torch lights worked out at most in one step */
#define DROPPED_VERTS_MAX (DROPPED_MAX * MESH_ITEM_VERTS) /* shp-: a fence's three boxes */

typedef struct {
    bool live;
    int id, count;
    float x, y, z;    /* the middle of its foot */
    float vx, vy, vz; /* blocks a second */
    float age;        /* seconds since it dropped */
    float t;          /* torch light of its cell (mesh.h) */
    int lit_at[3];    /* the cell t was worked out for */
    unsigned lit_edits; /* the world's torch_edits then */
    float lit_age;    /* seconds since */
} DroppedItem;

typedef struct {
    DroppedItem d[DROPPED_MAX];
    uint32_t rng; /* the random sequence: the same drops pop the same way */
    int lit_next; /* where the next step starts looking for a stale torch light */
} Dropped;

/* No drops, the random sequence at its start. */
void dropped_init(Dropped *d);

/* n of id pop out with their foot's middle at (x, y, z): joined to a drop
 * near enough with room, else as new drops of at most STACK_MAX each.
 * Nothing for n < 1 or an id no slot may hold, air included. */
void dropped_pop(Dropped *d, float x, float y, float z, int id, int n);

/* Move every drop on by dt seconds against the blocks of w, end the ones
 * whose time is up, and work out again the torch light of those that need
 * it, DROPPED_LIGHTS_A_STEP at most. */
void dropped_step(Dropped *d, const World *w, float dt);

/* The player, feet's middle at (px, py, pz), picks up what is in reach
 * into hb and bag. Returns how many things went in. */
int dropped_pickup(Dropped *d, Hotbar *hb, Bag *bag, float px, float py, float pz);

/* bugs-7 (dropped_room.c): a place for a new drop when all DROPPED_MAX are
 * live. Two equal plain drops within 3 blocks that fit in one stack join
 * (the older one's age stays) and the freed place is it; else the least
 * valuable drop's place: a plain stack before a tool, the smallest stack,
 * the oldest of those. The caller overwrites it. */
DroppedItem *dropped_room(Dropped *d);

/* How many drops there are now. */
int dropped_live(const Dropped *d);

/* Every drop: a block's copy (mesh_block() shrunk to DROPPED_SIZE, turned
 * DROPPED_SPIN a second) or an item's picture facing the camera, bobbing
 * DROPPED_BOB over its foot, with its cell's torch light. Returns the
 * number of vertices written. */
int dropped_build(const Dropped *d, const Camera *cam, MeshVertex out[DROPPED_VERTS_MAX]);

/* OPT-12: the drops of spot s (mesh_pack.h) among them, packed: what the
 * game draws. Returns the number of faces (DROPPED_FACES_MAX at most of
 * both spots). */
#define DROPPED_FACES_MAX (DROPPED_VERTS_MAX / MESH_FACE_VERTS)
int dropped_pack(const Dropped *d, const Camera *cam, const PackSpot *s, PackedVertex *out);

#endif
