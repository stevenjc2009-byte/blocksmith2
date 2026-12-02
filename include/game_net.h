#ifndef GAME_NET_H
#define GAME_NET_H

#include <stdbool.h>
#include <stdint.h>

#include "joinform.h"
#include "netplay.h"
#include "survive.h"
#include "weather.h"

/* Row 9-15: the game's side of playing on a server (netplay.h over
 * netsock.h). The server's edits go into the world (and its meshes), the
 * world's edits go to it; its animals and drops are copied into
 * survive.c's each frame (survive_net()); what it gives, hurts, moves,
 * the time and the weather land in the game; a chest open is kept in step
 * with it; the bag goes to it when it changes; where the player is goes
 * at most 10 times a second, and only when it moved more than a little.
 * One game at a time. 3DS only, so not in the PC tests (but for
 * game_net_mirror()). */

/* Start joining the server f's code names, as f's name tag, with this
 * look. False, with *why, if it could not even start. */
bool game_net_join(const JoinForm *f, const uint8_t outfit[NET_OUTFIT], const char **why);
/* dt seconds on while joining, before the world is made: NP_*. */
int game_net_wait(float dt);
/* What the server said on joining (NP_PLAYING). */
const NetWelcome *game_net_welcome(void);
/* Play: sp's world (made from the welcome's seed, nothing loaded yet)
 * joined to the server; the player, its look and its bag as the welcome
 * says. The time of day and the weather follow the server's. */
void game_net_play(const SurviveParts *sp, float *daytime, Weather *weather);
/* A server game is being played. */
bool game_net_on(void);
/* Each frame, after the player moved: false once the game has ended
 * (kicked, banned, the server gone; game_net_reason()). down: keys_down(). */
bool game_net_frame(const SurviveParts *sp, bool sneak, uint32_t down, float dt);
/* RESPAWN tapped, before survive_respawn(): what the death rule spills
 * goes onto the server's ground (survive.c's own drops are the server's
 * copy there). */
void game_net_spill(const SurviveParts *sp);
/* QUIT: say goodbye and close. */
void game_net_leave(void);
/* Why the game ended, in capitals. */
const char *game_net_reason(void);
/* Let go of it all (survive.c back to its own animals). */
void game_net_free(void);

/* The server's animals and drops (nc) into cs and d, slot for slot, where
 * they are drawn now, with their light (game_net_mirror.c, pure C). */
void game_net_mirror(const NetClient *nc, const World *w, Creatures *cs, Dropped *d, float dt);

/* The other players (nc->remote[], netclient_remote_pose(), name tags
 * in nc->remote[slot].name), for drawing them: NULL when not on a
 * server. Called from view_draw() (view.c). */
const NetClient *game_net_remotes(void);

#endif
