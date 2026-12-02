#ifndef SAVE_MAP_H
#define SAVE_MAP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "mapstore.h"
#include "save.h"
#include "save_job.h"

/* map.dat (roadmap row 7-04): where the player has been (mapstore.h), next
 * to a world's world.dat. Its mark "BS2M", version 2, how many full chunks, then
 * each one's cx and cz (4 bytes each) and its 256 top blocks and 256
 * heights (a byte each), then how many coarse chunks and each one's cx, cz,
 * 16 tops and 16 heights, and a CRC-32 at the end, as the other files.
 * Version 1 (full chunks only, up to 1024, no coarse part) is still read;
 * what does not fit the full tier is kept coarse. It is
 * written with every save (the SAVE button, the autosave, the lid and HOME,
 * START), packed into the job with the other files (save_map_job_add()),
 * and read when the world opens (savebg.c). A world saved before row 7-04
 * has none: its map starts empty and fills as the player walks. A file that
 * is missing, short, damaged or of another version also reads as an empty
 * map; it never stops a world loading. */

#define SAVE_MAP_CHUNK_BYTES (8 + 2 * MAP_COLUMNS)
#define SAVE_MAP_FAR_BYTES (8 + 2 * MAP_FAR_COLUMNS)
/* Version 2: header, nf full chunks, a count of nr coarse ones, those, CRC. */
#define SAVE_MAP_SIZE(nf, nr) (12 + (nf) * SAVE_MAP_CHUNK_BYTES + 4 + (nr) * SAVE_MAP_FAR_BYTES + 4)
/* Version 1 (still read): header, n full chunks, CRC. */
#define SAVE_MAP_V1_SIZE(n) (12 + (n) * SAVE_MAP_CHUNK_BYTES + 4)
#define SAVE_MAP_MAX SAVE_MAP_SIZE(MAP_CHUNKS, MAP_FAR_CHUNKS) /* the biggest version 2 file */
#define SAVE_MAP_V1_MAX 1024 /* chunks in the biggest version 1 file (read still) */
/* The biggest map.dat of either version: what a read or a backup makes room for. */
#define SAVE_MAP_FILE_MAX     (SAVE_MAP_V1_SIZE(SAVE_MAP_V1_MAX) > SAVE_MAP_MAX ? SAVE_MAP_V1_SIZE(SAVE_MAP_V1_MAX) : SAVE_MAP_MAX)

/* How many bytes save_map_pack() writes for ms. */
size_t save_map_size(const MapStore *ms);

/* ms into out (save_map_size() bytes); returns that size. */
size_t save_map_pack(const MapStore *ms, uint8_t *out);

/* Is in (n bytes) a whole map.dat the game would take: sealed, its size
 * right for its counts, every top block a block and
 * every height inside the world, and no chunk twice? */
bool save_map_ok(const uint8_t *in, long n);

/* in (n bytes) into ms; false (ms untouched) unless save_map_ok(). */
bool save_map_unpack(const uint8_t *in, long n, MapStore *ms);

/* The open world's map.dat into ms. False if it has none, or none that
 * reads whole: ms is then left empty. */
bool save_map_read(const SaveWorld *sw, MapStore *ms);

/* Pack ms as the world folder sw's map.dat onto the end of job j, after
 * save_job_take(). False (and the job counts a failure) if the job is full
 * or there is no memory. Nothing is done with no ms or no folder. */
bool save_map_job_add(SaveJob *j, const MapStore *ms, const SaveWorld *sw);

#endif
