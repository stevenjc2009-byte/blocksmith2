#ifndef WAYPOINT_H
#define WAYPOINT_H

#include <stdbool.h>
#include <stdint.h>

#include "maptab.h"
#include "net_msg.h"

/* UI-1: waypoints on the map. The MARK button (bottom right of the open
 * map) turns waypoint mode on (BUILD off); a tap on a column then asks
 * for a name on the keyboard (survive_wp.c, 3DS), and on a server whether
 * the other players see it too ("Only me" or "Everyone"). A tap within
 * WP_NEAR columns of one of our own waypoints asks again for that one:
 * renamed, shared or not, or removed. Up to WP_OWN of our own, each a
 * colour of its own (its index), drawn as a filled square with its name;
 * the ones others share with us (up to WP_OTHER) as an open square. Off
 * the view each sticks to the nearest edge, pointing the way.
 *   Alone, ours are kept in the world's waypoints.dat (save_waypoints.h);
 * there is no one to share with, so the keyboard asks only for the name.
 * On a server ours are the server's (marks.txt, by the 3DS's id), sent as
 * NET_C_MARK and told back on joining; what others share comes as
 * NET_S_MARK. Pure C, so the PC tests run it. */

#define WP_OWN NET_MARK_MAX /* 8 */
#define WP_OTHER 24
#define WP_NEAR 3 /* columns: a tap this near one of ours is that one */

typedef struct {
    bool live, shared;
    uint8_t color, dim; /* dim: the world it is in (UNDER_OVER, UNDER_BELOW) */
    int32_t x, z;       /* the block column */
    uint8_t index;      /* its owner's number for it, 0 .. WP_OWN - 1 */
    char name[NET_MARK_NAME + 1];
    char owner[NET_NAME_MAX + 1]; /* others' only */
} Waypoint;

typedef struct {
    Waypoint own[WP_OWN];
    Waypoint other[WP_OTHER];
    uint8_t dim;  /* the world the player is in: only its waypoints show */
} Waypoints;

/* The keyboard's answer (survive_wp.c maps the 3DS keyboard's buttons). */
enum {
    WP_ANSWER_LEFT,     /* Cancel (a new one) or Remove (one of ours) */
    WP_ANSWER_ONLY_ME,  /* kept, the others do not see it; alone: OK */
    WP_ANSWER_EVERYONE, /* kept and shared (on a server only) */
};

/* The game's (one world at a time). */
Waypoints *waypoints_live(void);

/* None at all; the others' only (leaving a server). */
void waypoints_clear(Waypoints *wp);
void waypoints_others_clear(Waypoints *wp);

/* A free index of our own, or -1 (all WP_OWN used). */
int waypoints_free(const Waypoints *wp);

/* Our own nearest to column (x, z) of world dim, WP_NEAR columns at most
 * each way, or -1. */
int waypoints_near(const Waypoints *wp, int dim, int x, int z);

/* A typed name cleaned as chat is (netname_chat()) and cut to
 * NET_MARK_NAME; blank becomes "MARK n" (n: index + 1). */
void waypoint_name_clean(const char *typed, int index, char out[NET_MARK_NAME + 1]);

/* The keyboard answered for column (x, z) of world dim, which is our
 * waypoint `index` (-1: a new one). Sets, shares or removes it. True if
 * something changed: *out is then what the server is told (NET_C_MARK;
 * flags 0: gone). Alone (online false) EVERYONE counts as ONLY_ME. A new
 * one with no room, or LEFT on a new one, changes nothing. */
bool waypoints_answer(Waypoints *wp, int index, int answer, const char *typed, bool online, int dim, int x, int z,
                      NetMark *out);

/* A NET_S_MARK from the server: owner "" is ours (told back on joining),
 * else another player's, kept by (owner, index); flags 0 takes it away. */
void waypoints_heard(Waypoints *wp, const NetMark *m);

/* A waypoint's colour (0 .. NET_MARK_COLORS - 1) as 0xRRGGBB. */
int waypoint_rgb(int color);

/* waypoint_draw.c: wp's waypoints of its world over the open map m. */
void waypoints_draw_bgr8(unsigned char *buf, int w, int h, const MapTab *m, const Waypoints *wp);

#endif
