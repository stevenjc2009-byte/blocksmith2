#ifndef LAVA_H
#define LAVA_H

#include <stdbool.h>

#include "player.h"
#include "world.h"

/* cav- group: lava (block.h's BLOCK_LAVA) burns the player who touches
 * it. It is solid, so the body never goes into it: standing on it, or
 * pressed against its side or under it, is touching. In a survival world
 * (survival_hurt() keeps creative safe) the first touch burns at once,
 * then once every LAVA_EVERY seconds while the touch lasts. Pure C, no 3DS
 * calls, so the PC tests run it. */

#define LAVA_HURT 4        /* half hearts a burn takes: two hearts, as Minecraft's lava */
#define LAVA_EVERY 0.5f    /* seconds between burns */
#define LAVA_REACH 0.05f   /* how far past the body's box a touch reaches */

/* Is any lava cell within LAVA_REACH of the player's box (PLAYER_HALF
 * round its middle, its feet up PLAYER_HEIGHT)? */
bool lava_touching(const World *w, const Player *p);

/* Step the burn by dt seconds: *wait is the time to the next burn (0 to
 * start). Returns the half hearts to take this step: LAVA_HURT when a
 * burn falls due while touching, else 0. Not touching sets *wait back to
 * 0, so the next touch burns at once. */
int lava_burn(float *wait, bool touching, float dt);

#endif
