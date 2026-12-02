#include <3ds.h>

#include "chatinput.h"
#include "game_net.h"
#include "lidsave.h"
#include "net_msg.h"
#include "survive_chat.h"

/* mp-: the chat keyboard (survive_chat.h), after survive_sign_edit(). */

void survive_chat_edit(bool online)
{
    SwkbdState kb;
    char text[NET_CHAT_MAX * 4 + 4]; /* UTF-8: up to 4 bytes a character */
    NetClient *nc = game_net_client();
    bool ok;

    if (!chatinput_can_open(nc, online, false))
        return;
    swkbdInit(&kb, SWKBD_TYPE_NORMAL, 2, NET_CHAT_MAX);
    swkbdSetHintText(&kb, "Say something to the server");
    swkbdSetValidation(&kb, SWKBD_NOTEMPTY_NOTBLANK, 0, 0);
    text[0] = '\0';
    lidsave_hook_pause(true); /* the keyboard is no trip to the HOME Menu: no save */
    ok = swkbdInputText(&kb, text, sizeof text) == SWKBD_BUTTON_CONFIRM;
    lidsave_hook_pause(false);
    chatinput_submit(nc, ok, text); /* blank, Cancel: nothing; else cleaned and capped */
    hidScanInput(); /* the keys that shut the keyboard press nothing here (start.c) */
}
