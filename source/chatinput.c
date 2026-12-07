#include "chatinput.h"

#include <stddef.h>
#include <stdio.h>

#include "net_msg.h"
#include "netname.h"

/* mp-: chat typed on a server (chatinput.h). */

bool chatinput_can_open(const NetClient *nc, bool online, bool dead)
{
    return online && nc != NULL && nc->phase == NETC_PLAYING && !dead;
}

bool chatinput_submit(NetClient *nc, bool confirmed, const char *typed)
{
    char line[4 * NET_CHAT_MAX], text[NET_CHAT_MAX + 1]; /* line: as typed, letters the font lacks too */

    if (nc == NULL || !confirmed || typed == NULL)
        return false;
    snprintf(line, sizeof line, "%s", typed);
    if (line[0] == '/')
        line[0] = '!'; /* MP-2: a command, as the server reads one (srv_cmd.c) */
    netname_chat(line, text);
    if (text[0] == '\0')
        return false;
    netclient_chat(nc, text);
    return true;
}
