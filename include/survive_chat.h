#ifndef SURVIVE_CHAT_H
#define SURVIVE_CHAT_H

#include <stdbool.h>

/* mp-: typing chat on a server, the 3DS keyboard (chatinput.h has the
 * rules). 3DS only; survive_sign.c's pattern. */

/* The CHAT button tapped: opens the keyboard if chatinput_can_open() (online
 * is the game's net flag); OK sends the line (blank or Cancel sends
 * nothing). The game is held while the keyboard is up, as for a sign. */
void survive_chat_edit(bool online);

#endif
