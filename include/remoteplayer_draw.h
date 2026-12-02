#ifndef REMOTEPLAYER_DRAW_H
#define REMOTEPLAYER_DRAW_H

#include "camera.h"
#include "mat4.h"
#include "remoteplayer.h"
#include "survive.h"

/* Row 9-16: other players drawn in the game (remoteplayer.h has the
 * rules). The network code fills the one table remote_players() gives:
 * remotes_join() as a player comes, remote_update() / remote_swing() and
 * the held, sneak fields as it hears, remotes_leave() as they go. The
 * view (view.c) does the rest each frame. 3DS only.
 *
 * Built with EXTRA_DEFS=-DBS2_TEST_REMOTE, one made-up player, STEVE,
 * walks round a circle 6 blocks in front of where the camera first looks,
 * heard 10 times a second, so the emulator shows one (default build: no). */

/* The game's other players. */
RemotePlayers *remote_players(void);

/* Move everyone on dt seconds and draw their bodies (their light from
 * sp's world). Between the world's solid draws. */
void remote_draw(const SurviveParts *sp, const Mat4 *mvp, float dt);

/* Their name tags over everything, seen from eye: the frame's last draw
 * (it leaves the light at 1, fog off). */
void remote_draw_tags(const Camera *eye, const Mat4 *mvp);

/* Free the vertex memory. */
void remote_draw_exit(void);

#endif
