#ifndef JOINSCREEN_H
#define JOINSCREEN_H

#include <3ds.h>
#include <stdbool.h>
#include <stdint.h>

#include "fps.h"
#include "net_msg.h"

/* Row 9-15: the JOIN SERVER screen's loop (joinform.h draws it), opened by
 * JOIN (or D-pad Left) on the world list and the new-world screen. Y types
 * the name tag and X the server code on the 3DS keyboard, each checked
 * (joinform_name(), joinform_code()) and kept in SAVE_ROOT/join.dat with
 * the lasting id; A joins (game_net.h), CONNECTING then JOINING showing
 * till the server lets us in, or why not in red; B goes back (and stops a
 * join). The top screen goes on showing the title screen. 3DS calls, so
 * not in the PC tests. show_fps: draw the frame counter. */

typedef enum {
    JOIN_BACK, /* back to the screen it came from */
    JOIN_PLAY, /* joined: game_net_welcome() says the world */
    JOIN_QUIT  /* START, or the system closing the game */
} JoinResult;

JoinResult joinscreen_run(FpsCounter *fps, u64 *paced, bool show_fps,
                          const uint8_t outfit[NET_OUTFIT]);

/* A game on a server ended (why: game_net_reason()): the start screens
 * show why first, till A. */
void joinscreen_left(const char *why);
/* That screen, if a game ended: false if the system is closing the game. */
bool joinscreen_show_left(FpsCounter *fps, u64 *paced, bool show_fps);

#endif
