#ifndef GAME_NET_H
#define GAME_NET_H

#include <stdbool.h>
#include <stdint.h>

#include "joinform.h"
#include "netchat.h"
#include "netplay.h"
#include "remoteplayer.h"
#include "survive.h"
#include "weather.h"

/* Row 9-15: the game's side of playing on a server (netplay.h over
 * netsock.h). The server's edits go into the world (and its meshes), the
 * world's edits go to it; its animals and drops are copied into
 * survive.c's each frame (survive_net()); what it gives, hurts, moves,
 * the time and the weather land in the game; a chest open is kept in step
 * with it (netbox.h); the bag goes to it when it changes; where the player is goes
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
/* MP-1: R on another player sends a hit (the server decides); a player
 * whose health fell gets a red mark (game_net_pvp.c). */
void game_net_pvp(const SurviveParts *sp, uint32_t down);
/* und-: RESPAWN tapped on a server: game_net_spill(), then
 * survive_respawn(); below, the server is asked to take the player up
 * first and the respawn follows its NETC_EV_DIM (true: waiting). */
bool game_net_respawn(const SurviveParts *sp, int view);
/* und-: at the join, the world the server has the player in (welcome.dim);
 * on NETC_EV_DIM, the world swapped and the player put at ev->pos
 * (game_net_dim.c); at the end, single play's link and sky light reset. */
void game_net_dim_join(const SurviveParts *sp, int dim);
void game_net_dim(const SurviveParts *sp, const NetEvent *ev);
void game_net_dim_free(void);
/* mp-: BottomParts.box_wait on a server: the chest open waits for the
 * server's slots (netbox_waiting()). */
bool game_net_box_wait(const Chest *ch);
/* mp-: BottomParts.chat on a server: its chat and who came and went. */
const ChatLog *game_net_chat(void);
/* mp-: the walk (blocks a second) with a monster's knock added (knock.h);
 * nothing off a server. */
void game_net_knock(float *vx, float *vz, float dt);
/* mp-: the words now on sign (x, y, z) (blank: rubbed out) to the server. */
void game_net_sign(int x, int y, int z, const char *text);
/* mp-: the connection while playing on a server, NULL otherwise (chat). */
NetClient *game_net_client(void);
/* QUIT: say goodbye and close. */
void game_net_leave(void);
/* Why the game ended, in capitals. */
const char *game_net_reason(void);
/* Let go of it all (survive.c back to its own animals). */
void game_net_free(void);

/* The server's animals and drops (nc) into cs and d, slot for slot, where
 * they are drawn now, with their light (game_net_mirror.c, pure C). */
void game_net_mirror(const NetClient *nc, const World *w, Creatures *cs, Dropped *d, float dt);

/* Row 9-16's bodies and name tags fed from the network: which of
 * nc->remote[] are in rps (remoteplayer.h) and what was last given it. */
typedef struct {
    bool in[NET_SLOTS];
    float at[NET_SLOTS];       /* the lerp.at of the place last given */
    uint8_t hits[NET_SLOTS];   /* the hit count last seen */
    char name[NET_SLOTS][NET_NAME_MAX + 1];
} NetRemoteSync;

/* Each frame after the pump (game_net_frame()), into rps (remote_players()
 * on the 3DS): a player seen joins with their chosen name and look
 * (remotes_join() cleans the name), one gone leaves, a new place goes to
 * remote_update(), a hit or place swings, held and sneak copied. The
 * player's own slot is left out. s zeroed to start (game_net_remotes.c,
 * pure C). */
void game_net_remotes_sync(NetRemoteSync *s, const NetClient *nc, RemotePlayers *rps);

#endif
