#ifndef CHATINPUT_H
#define CHATINPUT_H

#include <stdbool.h>

#include "netclient.h"

/* mp-: typing a chat message on a server (the keyboard itself is
 * survive_chat.c, 3DS only). The rules here are pure C, so the PC tests run
 * them: when the CHAT button may open the keyboard, and what a typed line
 * becomes. The button is the SAVE spot, which a server game does not use. */

/* May the keyboard open? Only joined to a server (online, nc playing), and
 * not on the death screen. nc NULL: single player, never. */
bool chatinput_can_open(const NetClient *nc, bool online, bool dead);

/* The keyboard shut: confirmed false (cancel) or a line with nothing left
 * once cleaned (netname_chat(): font letters, at most NET_CHAT_MAX) sends
 * nothing. Else the cleaned line goes to the server (netclient_chat()).
 * True if one was sent. */
bool chatinput_submit(NetClient *nc, bool confirmed, const char *typed);

#endif
