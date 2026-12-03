#ifndef BLOB_SHADOW_H
#define BLOB_SHADOW_H

#include "creature.h"
#include "mesh.h"
#include "world.h"

/* v0.4.0 looks (LIGHT-12): a soft dark blob on the ground under the player
 * and the nearest animals, so they stand on the ground instead of floating
 * over it. Plain C, no 3DS calls: blob_shadow_draw.c draws the squares
 * with the see-through draw, in the tile TILE_BLOB_SHADOW (a black disc
 * that fades at its edge, blocktex_spare.c). One square (6 vertices) each. */
#define BLOB_SHADOWS_MAX 12       /* animals shadowed at once: 72 vertices */
#define BLOB_SHADOW_RANGE 14.0f   /* blocks from the camera */
#define BLOB_SHADOW_REACH 3       /* ground searched this many cells below the feet */
#define BLOB_SHADOW_LIFT 0.05f    /* above the ground, to stay clear of its face */
#define BLOB_SHADOW_VERTS 6

/* The square under a body standing with its feet at (x, y, z), half its
 * width `half`, on the tile whose corners are `uv` (u0, v0, u1, v1): written to out, 6 vertices, flat, facing up. The ground is
 * the first cell stopping the player (player_solid()) within BLOB_SHADOW_REACH
 * cells under the feet; the higher the body is over it, the smaller the
 * square (down to a third), and with no ground that close none is made
 * (returns 0; else 6). */
int blob_shadow_quad(const World *w, float x, float y, float z, float half, const float uv[4],
                      MeshVertex out[BLOB_SHADOW_VERTS]);

/* The animals to shadow, nearest first: live ones within BLOB_SHADOW_RANGE
 * of (x, y, z), not floating (a squid), at most BLOB_SHADOWS_MAX; their
 * indices into cs->c. Returns how many. */
int blob_shadow_pick(const Creatures *cs, float x, float y, float z, int out[BLOB_SHADOWS_MAX]);

#endif
