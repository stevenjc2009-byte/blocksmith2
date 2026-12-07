#include <3ds.h>

#include "game_net.h"
#include "lidsave.h"
#include "survive_wp.h"
#include "waypoint.h"

/* UI-1: the waypoint keyboard (survive_wp.h). */

static SwkbdButton ask(SwkbdState *kb, char *text, int cap)
{
    SwkbdButton b;

    lidsave_hook_pause(true); /* the keyboard is no trip to the HOME Menu: no save */
    b = swkbdInputText(kb, text, (size_t)cap);
    lidsave_hook_pause(false);
    hidScanInput(); /* the keys that shut the keyboard press nothing here (start.c) */
    return b;
}

void survive_wp_ask(MapTab *m, int dim, bool online)
{
    Waypoints *wp = waypoints_live();
    int index = waypoints_near(wp, dim, m->wp_x, m->wp_z), answer;
    NetClient *nc = game_net_client();
    char text[NET_MARK_NAME * 4 + 4]; /* UTF-8: up to 4 bytes a character */
    SwkbdState kb;
    SwkbdButton b;
    NetMark out;

    m->wp_ask = false;
    text[0] = '\0';
    if (index < 0 && waypoints_free(wp) < 0) {
        swkbdInit(&kb, SWKBD_TYPE_NORMAL, 1, 1);
        swkbdSetHintText(&kb, "All 8 waypoints used: tap one to remove it");
        swkbdSetValidation(&kb, SWKBD_ANYTHING, 0, 0);
        ask(&kb, text, sizeof text);
        return;
    }
    swkbdInit(&kb, SWKBD_TYPE_NORMAL, online ? 3 : 2, NET_MARK_NAME);
    swkbdSetHintText(&kb, index < 0 ? "Name the waypoint" : "Rename the waypoint, or remove it");
    if (index >= 0)
        swkbdSetInitialText(&kb, wp->own[index].name);
    swkbdSetValidation(&kb, SWKBD_ANYTHING, 0, 0); /* blank: "MARK n" */
    swkbdSetButton(&kb, SWKBD_BUTTON_LEFT, index < 0 ? "Cancel" : "Remove", false);
    if (online) {
        swkbdSetButton(&kb, SWKBD_BUTTON_MIDDLE, "Only me", true);
        swkbdSetButton(&kb, SWKBD_BUTTON_RIGHT, "Everyone", true);
    } else {
        swkbdSetButton(&kb, SWKBD_BUTTON_RIGHT, "OK", true);
    }
    b = ask(&kb, text, sizeof text);
    if (b == SWKBD_BUTTON_LEFT)
        answer = WP_ANSWER_LEFT;
    else if (b == SWKBD_BUTTON_MIDDLE || (b == SWKBD_BUTTON_RIGHT && !online))
        answer = WP_ANSWER_ONLY_ME;
    else if (b == SWKBD_BUTTON_RIGHT)
        answer = WP_ANSWER_EVERYONE;
    else
        return; /* the keyboard failed: nothing */
    if (waypoints_answer(wp, index, answer, text, online, dim, m->wp_x, m->wp_z, &out) && online && nc)
        netclient_mark(nc, &out);
}
