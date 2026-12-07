#ifndef SAVE_REGION_H
#define SAVE_REGION_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "save.h"

/* OPT-14: region files. A world's chunks are kept SAVE_REGION by
 * SAVE_REGION to a file, "r<rx>z<rz>.reg", not one file each (v0.3.1's
 * "x<cx>z<cz>.chk", still read, save_files.c). A region file is a head
 * (mark "BS2R", version, rx, rz, then each chunk's offset and length,
 * SAVE_REGION_SLOTS of them, chunk z then x, 0 0 for none, then a CRC of
 * the head) followed by the chunks' files, each just as save_chunk_pack()
 * makes it (sealed, so each checks on its own). A region file is written
 * whole as <name>.tmp, then put in place (remove, rename), as every file
 * is: a power cut or a full card leaves the one before. */

#define SAVE_REGION 4
#define SAVE_REGION_SLOTS (SAVE_REGION * SAVE_REGION)
#define SAVE_REGION_HEAD (16 + 8 * SAVE_REGION_SLOTS + 4)
_Static_assert(SAVE_REGION_SLOTS <= 32, "a region's slots fit a uint32_t of bits");

/* The region chunk (cx, cz) is in (floor division) and its slot there. */
int save_region_of(int c);
int save_region_slot(int cx, int cz);

/* A region file's name, "r-1z0.reg" (at least 32 bytes), and the region a
 * name is for: "r<rx>z<rz>.reg" or "...reg.tmp", numbers as
 * save_chunk_name() writes them; *tmp says which. */
void save_region_name(char *out, int rx, int rz);
bool save_region_name_parse(const char *name, int *rx, int *rz, bool *tmp);

/* dir/<region of (cx, cz)>; false if it does not fit. */
bool save_region_path(char out[SAVE_PATH_MAX], const char *dir, int cx, int cz);

/* Add each chunk the region file at path (or, if it cannot be opened or
 * its head is not whole, its .tmp) has to set. False only if the set is out of memory. */
bool save_region_scan(const char *path, int rx, int rz, SaveChunkSet *set);

/* Chunk (cx, cz) from the region file at path (or its .tmp, as
 * save_region_scan() picks) into c, by way of buf (SAVE_CHUNK_FILE_MAX bytes).
 * False if it has no such chunk that unpacks. */
bool save_region_read(const char *path, int cx, int cz, uint8_t *buf, Chunk *c);

/* A chunk file to put in a region file. */
typedef struct {
    int cx, cz;
    const uint8_t *data; /* as save_chunk_pack() makes it */
    size_t n;
} SaveRegionNew;

/* Write the region file at path (region rx, rz) anew: the n chunks in nw,
 * then every other chunk the one there before held whole, then, for each
 * slot bit set in legacy whose chunk it held neither, that chunk's v0.3.1
 * file in path's folder (its .tmp if need be). Once it is in place, those
 * v0.3.1 files of the legacy slots it holds go. False, and the
 * file there before is as it was, if it could not be written. */
bool save_region_write(const char *path, int rx, int rz, const SaveRegionNew *nw, int n,
                       uint32_t legacy);

/* Copy the region file from (or its .tmp, as save_region_scan() picks) to
 * to, its whole chunks only (save_backup.c). False only if it could not
 * be written; true, writing nothing, if from holds no chunk. */
bool save_region_copy(const char *from, const char *to, int rx, int rz);

/* Before chunk (cx, cz) of sw is written to its region file: note it in
 * sw->saved and its region in sw->regions (false if out of memory), and
 * take out of sw->legacy, into *legacy as slot bits, the chunks of that
 * region still in v0.3.1 files, for the write to put in. (If the write
 * fails, those files stay and are still read, save_chunk_read().) */
bool save_region_claim(SaveWorld *sw, int cx, int cz, uint32_t *legacy);

#endif
