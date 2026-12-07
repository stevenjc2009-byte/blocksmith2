#ifndef SAVE_WAYPOINTS_H
#define SAVE_WAYPOINTS_H

#include <stdbool.h>
#include <stdint.h>

#include "save.h"
#include "save_job.h"
#include "waypoint.h"

/* waypoints.dat (UI-1): the world's own waypoints (waypoint.h), next to its
 * world.dat. Its mark "BS2Y", version 1, how many entries (WP_OWN), each
 * entry SAVE_WP_ENTRY bytes (flags: 1 live, 2 shared; colour; world; 0;
 * x and z, 4 bytes each; the name, 16 bytes, 0 after it), and a CRC-32 at
 * the end, as the other files. Written with every save, packed into the
 * job with the other files (save_waypoints_job_add()), and read when the
 * world opens (savebg.c). A world saved before UI-1 has none: no
 * waypoints. A file that is missing, short, damaged or of another version
 * reads as none too; it never stops a world loading. */

#define SAVE_WP_ENTRY 28
#define SAVE_WP_SIZE (12 + SAVE_WP_ENTRY * WP_OWN + 4)

/* wp's own into out. */
void save_waypoints_pack(const Waypoints *wp, uint8_t out[SAVE_WP_SIZE]);

/* Is in (n bytes) a whole waypoints.dat the game would take? */
bool save_waypoints_ok(const uint8_t *in, long n);

/* in (n bytes) into wp's own (the others untouched). Unless
 * save_waypoints_ok() and every entry sound, false and none. */
bool save_waypoints_unpack(const uint8_t *in, long n, Waypoints *wp);

/* The open world's waypoints.dat into wp. False if it has none, or none
 * that reads whole: wp then has none of its own. */
bool save_waypoints_read(const SaveWorld *sw, Waypoints *wp);

/* Pack wp as the world folder sw's waypoints.dat onto the end of job j,
 * after save_job_take(). False (and the job counts a failure) if the job
 * is full or there is no memory. Nothing is done with no wp or no folder. */
bool save_waypoints_job_add(SaveJob *j, const Waypoints *wp, const SaveWorld *sw);

#endif
