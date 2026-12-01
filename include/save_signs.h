#ifndef SAVE_SIGNS_H
#define SAVE_SIGNS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "save.h"
#include "save_job.h"
#include "sign.h"

/* signs.dat (roadmap row 7-10): the words on a world's signs (sign.h),
 * next to its world.dat. Its mark "BS2X" (files written before it carry
 * stats.dat's "BS2T" and still read),
 * version 1, how many signs, then each sign's x, y and z (4 bytes each)
 * and its SIGN_LINES lines of
 * SIGN_LINE_MAX bytes (a line's letters, then 0s to the end of it), and a
 * CRC-32 at the end, as the other files. It is packed with every save on
 * the game's thread (save_signs_job_add()) and written on the save thread
 * with the rest, and read when the world opens (savebg.c). A world saved
 * before row 7-10 has none, and no signs either. A file that is missing,
 * short, damaged, of another version, holding more than SIGN_MAX signs,
 * a letter the font lacks or the same place twice is not taken: every sign
 * is then blank. It never stops a world loading. */

#define SAVE_SIGN_BYTES (12 + SIGN_LINES * SIGN_LINE_MAX)
#define SAVE_SIGNS_SIZE(n) (12 + (n) * SAVE_SIGN_BYTES + 4)
#define SAVE_SIGNS_MAX SAVE_SIGNS_SIZE(SIGN_MAX)

/* How many bytes save_signs_pack() writes for ss. */
size_t save_signs_size(const Signs *ss);

/* ss into out (save_signs_size() bytes); returns that size. */
size_t save_signs_pack(const Signs *ss, uint8_t *out);

/* Is in (n bytes) a whole signs.dat the game would take: sealed, its size
 * right for its count (at most SIGN_MAX), every sign inside the world's
 * height with only the font's letters in its lines, and no place twice? */
bool save_signs_ok(const uint8_t *in, long n);

/* in (n bytes) into ss; false (ss untouched) unless save_signs_ok(). */
bool save_signs_unpack(const uint8_t *in, long n, Signs *ss);

/* The open world's signs.dat into ss. False if it has none, or none that
 * reads whole: every sign is then blank. */
bool save_signs_read(const SaveWorld *sw, Signs *ss);

/* Pack ss as the world folder sw's signs.dat onto the end of job j, after
 * save_job_take(). False (and the job counts a failure) if the job is full
 * or there is no memory. Nothing is done with no ss or no folder. */
bool save_signs_job_add(SaveJob *j, const Signs *ss, const SaveWorld *sw);

#endif
