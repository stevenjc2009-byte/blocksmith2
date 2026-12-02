#ifndef NETCHAT_H
#define NETCHAT_H

#include <stdbool.h>

#include "netclient.h"
#include "sign.h"

/* mp-: what a server says shown in the game (game_net.c, row 9-15): its
 * chat, and who came and went (the server's own "NAME JOINED" and "NAME
 * LEFT" lines), as the last few lines on the bottom screen, each for
 * NETCHAT_SECS; and the words on its signs, into the world's signs (the
 * sign meshes draw them). Lines are in capitals (the font has no small
 * letters) and wrapped at NETCHAT_COLS. Pure C, so the PC tests run it. */

#define NETCHAT_LINES 6
#define NETCHAT_COLS 52 /* letters across the bottom screen at scale 1, less a margin */
#define NETCHAT_SECS 12.0f
#define NETCHAT_X 4
#define NETCHAT_BOTTOM 194 /* the newest line ends here, just over the hotbar (y 200) */
#define NETCHAT_PITCH 9    /* older lines go up: a dark band behind each */

typedef struct ChatLog {
    char line[NETCHAT_LINES][NETCHAT_COLS + 1]; /* oldest first */
    float age[NETCHAT_LINES];
    int n;
} ChatLog;

/* No lines. */
void netchat_init(ChatLog *c);

/* A line from the player in slot (nc's name for it), or the server's own
 * (NET_FROM_SERVER), wrapped; the oldest go when there is no room. */
void netchat_add(ChatLog *c, const NetClient *nc, int slot, const char *text);

/* dt seconds older; lines older than NETCHAT_SECS go. */
void netchat_step(ChatLog *c, float dt);

/* An event: NETC_EV_CHAT into c, NETC_EV_SIGN's words written on signs.
 * True if it was one of them. */
bool netchat_event(ChatLog *c, const NetClient *nc, const NetEvent *ev, Signs *signs);

/* Draw the lines (BGR8, as font_draw_bgr8()) at NETCHAT_X, the newest
 * ending at NETCHAT_BOTTOM, each on a dark band so it reads over the
 * compass. */
void netchat_draw_bgr8(const ChatLog *c, unsigned char *buf, int w, int h);

#endif
