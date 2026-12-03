#ifndef GEN_JOB_H
#define GEN_JOB_H

#include <stdbool.h>
#include <stdint.h>

#include "trees.h"

/* hitch- (12-01): the village and ruin plans a new chunk's generation needs,
 * made a piece at a time over frames before world_load() makes the chunk.
 *
 * A chunk's trees, plants and structures look at the plans of the village
 * and ruin regions round it (structure.h, trees_blocked()). One not yet in
 * the plan caches was planned inside the load: a village plan looks at the
 * ground of 89 x 89 columns, up to six times, and made that load about ten
 * times a usual one (seed 2026 on a PC: 1.5 ms against 0.11; in Azahar a
 * 66 ms frame against 6). In pieces, a site grid's chunk of columns (or a
 * try's quick look, or a ruin's ground) at a time, the plans come out the
 * same, byte for byte, as village_plan() and ruin_plan() make them: they
 * are pure functions of the seed and the region. They go in the caches as
 * village_get() and ruin_get() would have put them, so the load finds them.
 *
 * One plan is made at a time, its site grid in a grid of its own, so a
 * village planned at once between two pieces (filling the shared grid)
 * cannot spoil it. Each thread makes its
 * own (gen_state.h). */

/* A piece of planning for chunk (cx, cz) of a world with this seed, or
 * none: true, having done nothing, when every plan its generation looks at
 * is in the caches, so world_load() of it plans nothing. A plan begun for
 * another chunk is finished first. */
bool gen_job_prep(uint32_t seed, int cx, int cz);

/* core-: how far past a chunk (blocks) gen_job_prep() looks for plans. */
#define GEN_JOB_REACH (TREES_REACH + 2 * TREES_CELL)

/* Drop a plan begun (it is begun again when asked for). */
void gen_job_reset(void);

#endif
