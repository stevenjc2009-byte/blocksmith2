#ifndef SKY_ENCLOSED_H
#define SKY_ENCLOSED_H

#include <stdbool.h>

#include "world.h"

/* PERF-3: is the eye shut in, so no sky can be seen from it, and the sun,
 * moon, clouds and rain need not be drawn? Pure C, so the PC tests can run it.
 *
 * Only when it can be sure. From the eye's block it spreads through every
 * block that is not an opaque cube (air, water, plants, glass, leaves,
 * doors, anything shaped: block_opaque()) and says "enclosed" only if that
 * whole space is walled in by opaque blocks within SKY_ENCLOSED_REACH
 * blocks of the eye, all in loaded chunks. Any of these says "open", and
 * the sky is drawn as before:
 * - the space reaches the top of the world, or the bottom, or a chunk that
 *   is not loaded, or the edge of the reach, or has more than
 *   SKY_ENCLOSED_CELLS blocks (a doorway, a shaft, a cave mouth, a window
 *   of glass, a long tunnel all end up here);
 * - the eye's own block is an opaque cube, or not in a loaded chunk;
 * - nothing opaque is above the eye in its column (checked first: open
 *   ground costs a column scan, not a search).
 * The answer is kept while the eye stays in one block and the world has no
 * edit (World.edits), and is worked out again at least every
 * SKY_ENCLOSED_AGE calls (edits that bypass world_set(), a server's). */

#define SKY_ENCLOSED_REACH 16  /* blocks from the eye's block, each way */
#define SKY_ENCLOSED_CELLS 1500
#define SKY_ENCLOSED_AGE 30

/* Is the eye at (x, y, z) in world w shut in as above? */
bool sky_enclosed(const World *w, float x, float y, float z);

/* Forget the kept answer (a new world). */
void sky_enclosed_reset(void);

#endif
