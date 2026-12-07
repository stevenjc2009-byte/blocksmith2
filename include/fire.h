#ifndef FIRE_H
#define FIRE_H

#include <stdbool.h>
#include <stdint.h>

#include "camera.h"
#include "creature.h"
#include "dropped.h"
#include "gamemode.h"
#include "hotbar.h"
#include "mesh.h"
#include "tool.h"
#include "water_flow.h"
#include "world.h"

/* PLAY-3: fire. No block id of its own (the ids are nearly all taken): a
 * fire is a flammable block (fire_flammable(): logs, planks, leaves, wool,
 * bookshelves and hay) on the list of burning cells, at most FIRE_MAX at
 * once. Flint and steel (ITEM_FLINT_STEEL, a tool of no kind with
 * FIRE_FLINT_USES uses) lights the block L points at; each light wears one
 * use in a survival world, none in a creative one.
 *
 * A burning block burns for FIRE_BURN_S and is then gone (world_break(), so
 * a torch on it or a ladder hung on it falls too; it drops nothing). Every
 * FIRE_SPREAD_S it tries each of its six neighbours, lighting one that is
 * flammable one try in FIRE_SPREAD_ONE_IN. Water next to a burning block puts it out (the block stays);
 * so does rain falling on it (open to the sky, in a place it rains). Fire
 * never lights next to water. A block no longer flammable (dug out, or
 * changed) stops burning at once.
 *
 * The player, an animal or a monster touching a burning block (or the
 * player lava) catches fire and burns for FIRE_CATCH_S after the last
 * touch: the player loses FIRE_HURT_HALF half hearts every FIRE_HURT_EVERY
 * seconds (survival_hurt(): none in a creative world), a creature
 * FIRE_MOB_HALF half points (use_shot(): a kill drops as a hit's). Water
 * puts either out at once.
 *
 * Not saved: a world read back has no fire (its blocks are whole). Alone in
 * a game only: on a server the world's blocks are the server's, so flint
 * and steel does nothing there. Pure C, no 3DS calls, so the PC tests run
 * it (fire.c, fire_hurt.c). */

#define FIRE_MAX 64
#define FIRE_BURN_S 12.0f       /* seconds a block burns before it is gone */
#define FIRE_SPREAD_S 2.5f      /* seconds between one block's tries to spread */
#define FIRE_SPREAD_ONE_IN 2    /* a try lights each flammable neighbour one in this many */
#define FIRE_FLINT_USES TOOL_FLINT_STEEL_USES /* flint and steel's uses (tool.h) */
#define FIRE_CATCH_S 4.0f       /* seconds the player or a creature burns after the last touch */
#define FIRE_HURT_EVERY 1.0f    /* seconds between two burns while on fire */
#define FIRE_HURT_HALF 1        /* the player's burn, in half hearts */
#define FIRE_MOB_HALF 2         /* a creature's, in half points */
#define FIRE_REACH 0.05f        /* how far past a body's box a touch reaches (as lava's) */
#define FIRE_SIZE 1.1f          /* the flame picture's width and height */
#define FIRE_VERTS_MAX (FIRE_MAX * MESH_FACE_VERTS)

typedef struct {
    int32_t x, z;
    int16_t y;
    float left;   /* seconds till it has burned away */
    float spread; /* seconds till its next try to spread */
} FireCell;

typedef struct {
    FireCell c[FIRE_MAX];
    int n;
    uint32_t rng;
    float clock;      /* seconds burned, for the flames' flicker */
    float mob_tick;   /* seconds till the creatures next burn */
    WaterFlowChange changed[FIRE_MAX]; /* the blocks burned away this update */
    int changed_n;
} Fires;

/* None burning. */
void fires_init(Fires *f);

/* Does b burn? */
bool fire_flammable(int b);

/* Is (x, y, z) burning? */
bool fire_at(const Fires *f, int x, int y, int z);

/* Light (x, y, z): false, and nothing lit, if its block does not burn, it
 * already burns, water is next to it, or FIRE_MAX burn already. */
bool fire_light(Fires *f, const World *w, int x, int y, int z);

/* dt seconds on: blocks burn away, spread, go out by water or rain
 * (raining: rain falls in this world now). Fills f->changed with the cells
 * burned away (for the meshes, meshes_water_changed()) and returns how
 * many. */
int fire_update(Fires *f, World *w, bool raining, float dt);

/* Is a burning cell within FIRE_REACH of the box from (x0, y0, z0) to
 * (x1, y1, z1)? */
bool fire_touching(const Fires *f, float x0, float y0, float z0, float x1, float y1, float z1);

/* The player's burn over dt (fire_hurt.c): *burning the seconds left of
 * it, *wait to its next hurt (both 0 to start). touch: touching fire or
 * lava now (it catches, or burns on); wet: in water (it goes out). Returns
 * the half hearts to take this step: FIRE_HURT_HALF when one falls due,
 * the first at once on catching. */
int fire_player_burn(float *burning, float *wait, bool touch, bool wet, float dt);

/* The creatures over dt: catching from f, put out in water, burned every
 * FIRE_HURT_EVERY (use_shot(), drops into d as a hit's in a survival
 * world). Returns how many were burned this step. */
int fire_mobs(Fires *f, const World *w, Creatures *cs, Dropped *d, const GameRules *r, float dt);

/* L with flint and steel in the hand at block (x, y, z): lights it
 * (fire_light()), wearing one use in a survival world. False, nothing
 * lit and nothing worn, if the hand holds no flint and steel or it does
 * not light. */
bool fire_strike(Fires *f, const World *w, Hotbar *hb, const GameRules *r, int x, int y, int z);

/* The flames' pictures, one facing the camera in front of each burning
 * block, at full light. Returns the vertices written (6 a flame). */
int fire_build(const Fires *f, const Camera *cam, MeshVertex out[FIRE_VERTS_MAX]);

#endif
