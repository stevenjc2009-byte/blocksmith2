#include "chatinput.h"

#include <stddef.h>

#include "net_msg.h"
#include "netname.h"

/* mp-: chat typed on a server (chatinput.h). */

bool chatinput_can_open(const NetClient *nc, bool online, bool dead)
{
    return online && nc != NULL && nc->phase == NETC_PLAYING && !dead;
}

bool chatinput_submit(NetClient *nc, bool confirmed, const char *typed)
{
    char text[NET_CHAT_MAX + 1];

    if (nc == NULL || !confirmed || typed == NULL)
        return false;
    netname_chat(typed, text);
    if (text[0] == '\0')
        return false;
    netclient_chat(nc, text);
    return true;
}
