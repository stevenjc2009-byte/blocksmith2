#ifndef SAVE_STATS_H
#define SAVE_STATS_H

#include <stdbool.h>
#include <stdint.h>

#include "save.h"
#include "save_job.h"
#include "stats.h"

/* stats.dat (roadmap row 7-06): the world's stats (stats.h), next to its
 * world.dat. Its mark "BS2T", version 1, how many counts (STATS_COUNT),
 * each count (4 bytes, in stats.h's order), and a CRC-32 at the end, as
 * the other files. It is written with every save (the SAVE button, the
 * autosave, the lid and HOME, START), packed into the job with the other
 * files (save_stats_job_add()), and read when the world opens (savebg.c).
 * MECH-24 added eight counts (STATS_COUNT 18); a file with the older ten (SAVE_STATS_SIZE_V1)
 * still reads, the new ones 0, and the next save writes all 18.
 * A new world, or one saved before row 7-06, has none: its stats start at
 * 0. A file that is missing, short, damaged or of another version also
 * reads as all 0; it never stops a world loading. What is part-way (a
 * second, a block) is not kept. */

#define SAVE_STATS_SIZE (12 + 4 * STATS_COUNT + 4)
#define SAVE_STATS_SIZE_V1 (12 + 4 * STATS_COUNT_V1 + 4) /* saved before MECH-24: 10 counts, the rest read 0 */

/* st into out. */
void save_stats_pack(const Stats *st, uint8_t out[SAVE_STATS_SIZE]);

/* Is in (n bytes) a whole stats.dat the game would take: SAVE_STATS_SIZE
 * bytes, sealed, its count STATS_COUNT? */
bool save_stats_ok(const uint8_t *in, long n);

/* in (n bytes) into st, nothing part-way. Unless save_stats_ok(), false
 * and st all 0. */
bool save_stats_unpack(const uint8_t *in, long n, Stats *st);

/* The open world's stats.dat into st. False if it has none, or none that
 * reads whole: st is then all 0. */
bool save_stats_read(const SaveWorld *sw, Stats *st);

/* Pack st as the world folder sw's stats.dat onto the end of job j, after
 * save_job_take(). False (and the job counts a failure) if the job is full
 * or there is no memory. Nothing is done with no st or no folder. */
bool save_stats_job_add(SaveJob *j, const Stats *st, const SaveWorld *sw);

#endif
