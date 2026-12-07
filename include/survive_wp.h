#ifndef SURVIVE_WP_H
#define SURVIVE_WP_H

#include <stdbool.h>

#include "maptab.h"

/* UI-1: a column tapped on the map in waypoint mode (m->wp_ask), asked
 * about on the 3DS keyboard (waypoint.h has the rules): a new waypoint's
 * name, or one of ours renamed or removed; on a server (online) whether
 * the others see it ("Only me", "Everyone"), and the server told. All
 * WP_OWN used and no waypoint near: the keyboard says so. The game is held
 * while the keyboard is up, as for a sign. 3DS only; survive_chat.c's
 * pattern. */
void survive_wp_ask(MapTab *m, int dim, bool online);

#endif
