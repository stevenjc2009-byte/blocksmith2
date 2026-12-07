#ifndef PISTON_H
#define PISTON_H

#include <stdbool.h>
#include <stdint.h>

#include "block.h"
#include "mesh.h"
#include "shape.h"
#include "world.h"

/* BUILD-5: pistons and sticky pistons. Powered by the circuits
 * (circuit.c), a piston pushes its head out of its front and up to
 * PISTON_PUSH_MAX blocks before it, each keeping its state; unpowered it
 * draws the head back, and a sticky one pulls the block in front of the
 * head back with it. The cell's state (chunk_state.h): the FACE_* its
 * front looks, and PISTON_OUT on a base pushed out. The head is a shaped
 * block (SHAPE_HEAD): a plate and an arm, solid, not opaque. Pure C, no
 * 3DS calls. */

#define PISTON_PUSH_MAX 12 /* blocks one piston moves, at most (Minecraft's) */
#define PISTON_FACING 7    /* state bits: the FACE_* its front looks */
#define PISTON_OUT 8       /* a base's: pushed out, its head in front */
#define PISTON_MOVED_MAX (PISTON_PUSH_MAX + 2) /* cells one push or pull changes: the base, the head's, the blocks' */
#define PISTON_STEEP 0.8f  /* radians of pitch past which one is put down facing up or down */

static inline bool piston_is_base(int b)
{
    return b == BLOCK_PISTON || b == BLOCK_STICKY_PISTON;
}

static inline bool piston_is_head(int b)
{
    return b == BLOCK_PISTON_HEAD || b == BLOCK_STICKY_HEAD;
}

/* The state a piston put down by a player looking yaw, pitch (camera.h)
 * takes: its front towards the player, up or down past PISTON_STEEP. */
int piston_place_state(float yaw, float pitch);

/* Can a piston move block b (state s)? Solid blocks but those that keep
 * things (block_holds()), signs, obsidian, lava, pushed-out bases and
 * heads; nothing that is not solid (a plant in the way is crushed; a
 * torch, dust, a rail, a ladder or a door stops the push). */
bool piston_movable(int b, int s);

/* The circuits' turn of the base at (x, y, z), powered or not: push out,
 * draw back, or nothing. The cells it changed go to moved; their count
 * (0: nothing changed, the push blocked or nothing to do). */
int piston_update(World *w, int x, int y, int z, bool powered, int32_t moved[PISTON_MOVED_MAX][3]);

/* world_break() of a cell that held b in state s: a pushed-out base's
 * head goes with it, and a head's base. */
void piston_broke(World *w, int x, int y, int z, int b, int s);

/* The tile face (FACE_*) of a base or head in state s shows. */
int piston_tile(int b, int s, int face);

/* The head's two boxes, a plate at its front and an arm back to the base
 * (shape.h); their count. */
int piston_head_boxes(int s, ShapeBox out[2]);

/* A cube face of a base (n vertices, mesh_face_lit()'s, at cell (x, y,
 * z)) given tile turned so its top points the way the front looks: on
 * the four sides only; the front and the back are left as they are. */
void piston_spin_uv(MeshVertex *v, int n, int tile, int s, int face, float x, float y, float z);

#endif
