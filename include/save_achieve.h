#ifndef SAVE_ACHIEVE_H
#define SAVE_ACHIEVE_H

#include <stdbool.h>
#include <stdint.h>

#include "achieve.h"
#include "save.h"
#include "save_job.h"

/* achievements.dat (roadmap row 7-07): which of the world's achievements
 * (achieve.h) have been earned, next to its world.dat. Its mark "BS2G"
 * (no other file has it), version 1, how many goals (ACHIEVE_COUNT; a file with the
 * older ACHIEVE_COUNT_V1 still reads, MECH-26), a
 * bit for each goal earned (4 bytes, goal 0 the lowest bit), and a CRC-32
 * at the end, as the other files. It is written with every save, packed
 * into the job with the other files (save_achieve_job_add()) and written
 * on the save thread, and read when the world opens (savebg.c). A new
 * world, or one saved before row 7-07, has none: nothing earned. A file
 * that is missing, short, damaged, of another version or count, or with a
 * bit past the last goal also reads as none earned; it never stops a
 * world loading. Banners not yet shown are not kept. */

#define SAVE_ACHIEVE_SIZE (12 + 4 + 4)

/* a into out. */
void save_achieve_pack(const Achieve *a, uint8_t out[SAVE_ACHIEVE_SIZE]);

/* Is in (n bytes) a whole achievements.dat the game would take:
 * SAVE_ACHIEVE_SIZE bytes, sealed, its count ACHIEVE_COUNT, no bit past
 * the last goal? */
bool save_achieve_ok(const uint8_t *in, long n);

/* in (n bytes) into a (achieve_init(), then the earned bits). Unless
 * save_achieve_ok(), false and none earned. */
bool save_achieve_unpack(const uint8_t *in, long n, Achieve *a);

/* The open world's achievements.dat into a. False if it has none, or none
 * that reads whole: none earned then. */
bool save_achieve_read(const SaveWorld *sw, Achieve *a);

/* save_achieve_read(), and when the world has none that reads whole (a new
 * world, or one made before row 7-07), a is marked achieve_seed(): its
 * counts already met are then earned quietly on the first frame. */
bool save_achieve_load(const SaveWorld *sw, Achieve *a);

/* Pack a as the world folder sw's achievements.dat onto the end of job j,
 * after save_job_take(). False (and the job counts a failure) if the job
 * is full or there is no memory. Nothing is done with no a or no folder. */
bool save_achieve_job_add(SaveJob *j, const Achieve *a, const SaveWorld *sw);

#endif
