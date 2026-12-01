#ifndef RUINS_INTERNAL_H
#define RUINS_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "ruins.h"

/* hitch- (12-01): ruin_plan_spawn() in steps (ruins.c), so gen_job.c can
 * make a plan over frames: base = ruin_base(); none if !ruin_chance(base);
 * else for each try t below RUIN_TRIES until one works: ruin_try_at() for
 * its middle (cx, cz), ruin_try_ground(), then ruin_try_village() (which
 * looks at the village of the region holding (p->x0, p->z0)). Not for the
 * rest of the game. */

#define RUIN_TRIES 3

uint32_t ruin_base(uint32_t seed, int rx, int rz);
bool ruin_chance(uint32_t base);
void ruin_try_at(uint32_t base, int rx, int rz, int t, int *cx, int *cz);
bool ruin_try_ground(uint32_t seed, uint32_t base, int t, int cx, int cz, bool has_spawn,
                     int spx, int spz, RuinPlan *p);
bool ruin_try_village(uint32_t seed, int cx, int cz, RuinPlan *p);

#endif
