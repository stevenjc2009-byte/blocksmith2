#ifndef NETNAME_H
#define NETNAME_H

#include <stdbool.h>

#include "net_msg.h"

/* mp-: a player's name tag, chosen on the join screen (1 to NET_NAME_MAX
 * letters). Only what the game's font draws (font.h) is kept: small
 * letters become capitals, '_' and '.' a '-', anything else is dropped;
 * spaces at the ends go and runs of spaces become one. Nothing left:
 * "PLAYER". Pure C.
 *
 * On a server every name is different: one already taken (capitals and
 * small letters alike) gets a number on its end, 2 then 3 and so on,
 * the name cut short to make room. */

void netname_clean(const char *typed, char out[NET_NAME_MAX + 1]);

/* Is name taken? taken(ctx, name) answers for the server. */
typedef bool (*NetNameTaken)(void *ctx, const char *name);

/* typed cleaned, then made unique with taken(). */
void netname_unique(const char *typed, NetNameTaken taken, void *ctx, char out[NET_NAME_MAX + 1]);

/* Chat words cleaned the same way (capitals, the font's letters, digits
 * and a few marks; others dropped), at most NET_CHAT_MAX. */
void netname_chat(const char *typed, char out[NET_CHAT_MAX + 1]);

#endif
