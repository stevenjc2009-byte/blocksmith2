#ifndef NETSLEEP_H
#define NETSLEEP_H

#include <stdbool.h>
#include <stdint.h>

/* MP-3 on a server: the night is the server's, slept by a share of its
 * players (server.cfg "sleep", srv_sleep.c). L on a bed at night there
 * makes it the player's bed and puts them in it (bed_shared(), bed.h):
 * their moves say so (NET_F_SLEEP) until they get up, walking more than
 * NETSLEEP_MOVE blocks from where they lay down, die, or the night is
 * over; the time does not jump on their own 3DS. Pure C, no 3DS calls
 * (game_net.c uses it). */

#define NETSLEEP_MOVE 1.0f

typedef struct {
    bool on;    /* in bed now */
    float x, z; /* where they lay down */
} NetSleep;

/* The server's time (NetWelcome/NetTime daytime: the time of day in the
 * low 16 bits, the days of the moon's cycle over them) as sky.h's. */
float netsleep_daytime(uint32_t wire);

/* Each frame: asked (bed_sleep_asked()) puts the player in bed at (x, z)
 * if it is night (bed_night(daytime)); true while they are in it. */
bool netsleep_step(NetSleep *ns, bool asked, float x, float z, bool dead, float daytime);

#endif
