#ifndef LIGHT_SKY_H
#define LIGHT_SKY_H

#include <stdbool.h>

#include "chunk.h"
#include "chunk_mesh.h"
#include "world.h"

/* Sky light (overnight 11-30: lighting): how much of the sky a cell sees,
 * so a roofed room or a cave is dark even at noon. Pure C, so the PC tests
 * can run it. Worked out when a chunk's mesh is built, never per frame.
 *
 * The rule, for every cell that lets light through (not block_opaque():
 * air, torches, water, plants, glass, ladders, doors):
 * - under the open sky (no opaque block anywhere above it in its column,
 *   leaves aside) it has LIGHT_SKY (15), less LIGHT_SKY_LEAF for every leaf
 *   block above it, never under 0;
 * - and any such cell has at least one of its six neighbours' level less
 *   LIGHT_SKY_STEP, so light spills in sideways under a roof, LIGHT_SKY_STEP
 *   a step: 13 one cell in, 11 two in, down to 1 seven in
 *   (LIGHT_SKY_REACH), then nothing.
 * A cell's level is the highest those give it; an opaque cell's is 0.
 * Light never comes from below the world (y under 0 is solid); above it
 * (y WORLD_HEIGHT and up) is open sky. A missing chunk is all air.
 *
 * The level becomes a brightness (light_sky_brightness()) that the vertex
 * shader multiplies the sky's light by (day, or the moon at night, sky.h).
 * light.h packs it beside the torch light in a vertex's t. */

#define LIGHT_SKY 15
#define LIGHT_SKY_STEP 2
#define LIGHT_SKY_LEAF 1
#define LIGHT_SKY_REACH ((LIGHT_SKY - 1) / LIGHT_SKY_STEP) /* 7 */

/* Work out the sky levels of the cells chunk c's mesh looks at: local x
 * and z from -1 to CHUNK_SIZE, y from ylo to yhi (clamped to the world),
 * with its eight neighbours nb (NB_* order; NULL or a NULL entry: no
 * chunk). Returns false when every one of those cells that lets light
 * through has LIGHT_SKY (nothing over them): then light_sky_level() gives
 * LIGHT_SKY for them all. */
bool light_sky_build(const Chunk *c, const Chunk *const nb[NB_COUNT], int ylo, int yhi);

/* The sky level (0 to LIGHT_SKY) of local cell (x, y, z) from the last
 * light_sky_build(), for a cell in the range it was asked for; LIGHT_SKY
 * for any other cell. */
int light_sky_level(int x, int y, int z);

/* fxp- (12-01): light_reuse() (light.h) for sky light, with
 * light_sky_build()'s answer in *shaded. */
bool light_sky_reuse(const Chunk *c, const Chunk *const nb[NB_COUNT], int ylo, int yhi, bool *shaded);
void light_sky_forget(void);

/* und- group: with open on (the underworld, which a red haze lights the
 * same everywhere, under.h) every cell has LIGHT_SKY: light_sky_build()
 * works nothing out and returns false. Off at first. Set it only with no
 * mesh being built. */
void light_sky_open(bool open);

/* A sky level as a brightness, 0 for 0 up to 1 for LIGHT_SKY: (level /
 * LIGHT_SKY) to the power 1.5, so the light fades gently near the opening
 * and faster deep inside, as Minecraft's does. */
float light_sky_brightness(int level);

/* The sky level of world cell (x, y, z) by the same rule, read straight
 * from the loaded chunks (an unloaded one is air): for the things not in a
 * chunk mesh (the held block, animals, drops). For an opaque cell, the
 * level of its brightest see-through neighbour (the light on its faces:
 * the cracks of a block being dug). 0 below the world, LIGHT_SKY above. */
int light_sky_world(const World *w, int x, int y, int z);

/* Can the block just changed at world (x, y, z) have changed any sky
 * level? Only if a cell under the open sky is within LIGHT_SKY_REACH steps
 * of it (otherwise no sky light comes near). If so writes the chunks whose
 * meshes look at cells it can have changed (cx0, cz0, cx1, cz1, inclusive)
 * to box and returns true. */
bool light_sky_touched_box(const World *w, int x, int y, int z, int box[4]);

#endif
