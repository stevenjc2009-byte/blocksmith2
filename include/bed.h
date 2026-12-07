#ifndef BED_H
#define BED_H

#include <stdbool.h>

#include "player.h"
#include "survival.h"
#include "world.h"

/* Sleeping in a bed (roadmap row 5-10, kickoff P-5). Pure C, no 3DS calls,
 * so the PC tests run it; survive.c calls it when L is pressed on either
 * half of a bed, in either game mode.
 *
 * L on a bed makes it the player's bed (survival.h keeps which): after
 * dying in a survival world they come back beside it, not at the world's
 * spawn, for as long as it stands. At night L also sleeps the night away:
 * the time of day (sky.h) jumps to BED_MORNING, sunrise, of the next day
 * (overnight 11-30: the moon moves on a phase). Night, for a bed,
 * is from a little after sunset, the light mostly gone, to a little before
 * sunrise: from BED_NIGHT_FROM up to (not including) BED_NIGHT_TO. In the
 * day L only makes it the player's bed. Nothing else jumps with the night:
 * the weather, the furnaces and hunger go on from where they were. */

#define BED_NIGHT_FROM 0.52f
#define BED_NIGHT_TO 0.98f
#define BED_MORNING 0.0f /* sunrise: the sun on the east horizon */

/* Can the player sleep at time t (its fraction is the time of day)? */
bool bed_night(float t);

/* L on the bed half at (x, y, z): it becomes s's bed and, at night,
 * *daytime becomes the next day's BED_MORNING. True if the night was slept. */
bool bed_use(Survival *s, float *daytime, int x, int y, int z);

/* The same for a bed in world dim (UNDER_*): a bed below does nothing, as
 * the player comes back above, where that bed is not (v0.4.0: L on one lost
 * the real bed). */
bool bed_use_in(int dim, Survival *s, float *daytime, int x, int y, int z);

/* MP-3: on a server (on: game_net.c) the night is not the player's own:
 * bed_use() at night makes it their bed and asks to sleep, the time left
 * alone (false); bed_sleep_asked() is true once after each such ask
 * (netsleep.h puts them in bed). */
void bed_shared(bool on);
bool bed_sleep_asked(void);

/* Respawning (survive.c), the chunks round s's bed loaded: stand p beside
 * the bed, on its first free spot. A spot is a cell beside either half
 * (the half L was pressed on first), on the bed's level, with the body
 * fitting there (fxs-: body.h, a shaped block's own boxes) and its cells
 * not water, stood on what is under it within a block (a slab at its top);
 * failing all of those, on top of either half. False, with p as
 * it was and s's bed forgotten, if s has no bed, the bed is gone (no bed
 * at its cell) or there is no such spot: the player then goes to the
 * world's spawn. */
bool bed_spawn(Survival *s, const World *w, Player *p);

#endif
