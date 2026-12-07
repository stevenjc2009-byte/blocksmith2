#ifndef SAVE_ARMOR_H
#define SAVE_ARMOR_H

#include <stdbool.h>
#include <stdint.h>

#include "armor.h"
#include "save.h"
#include "save_job.h"

/* armor.dat (PLAY-1): what the player wears (armor.h), next to world.dat, as
 * stats.dat is kept (save_stats.h). Its mark "BS2A", version 1, how many
 * places (ARMOR_PLACES), each place's item (4 bytes, 0 none), and a CRC-32.
 * Written with every save, read when the world opens. A world with none
 * (new, or saved before PLAY-1), or one whose file is missing, short,
 * damaged, of another version or naming a piece in the wrong place, opens
 * with nothing worn; it never stops a world loading. */

#define SAVE_ARMOR_SIZE (12 + 4 * ARMOR_PLACES + 4)

/* a into out. */
void save_armor_pack(const Armor *a, uint8_t out[SAVE_ARMOR_SIZE]);

/* Is in (n bytes) a whole armor.dat the game would take? */
bool save_armor_ok(const uint8_t *in, long n);

/* in (n bytes) into a, nothing part-way. Unless save_armor_ok(), false and
 * a is bare. */
bool save_armor_unpack(const uint8_t *in, long n, Armor *a);

/* The open world's armor.dat into a: false, and a bare, if it has none. */
bool save_armor_read(const SaveWorld *sw, Armor *a);

/* Pack a as sw's armor.dat onto the end of job j (as save_stats_job_add()). */
bool save_armor_job_add(SaveJob *j, const Armor *a, const SaveWorld *sw);

#endif
