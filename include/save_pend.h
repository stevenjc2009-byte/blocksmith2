#ifndef SAVE_PEND_H
#define SAVE_PEND_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "chunk.h"

/* OPT-14b: changed chunks put away while walking (world_unload(), the
 * store's save) are held here as packed chunk files, not written to their
 * region file at once on the game's thread. The next save (save_job_take())
 * takes them and writes them with the rest, one write per region file;
 * closing the folder writes what is still held. Held data is only lost if
 * the game crashes or loses power first, as an edit not yet saved is.
 *
 * Memory: at most SAVE_PEND_MAX chunks and SAVE_PEND_HARD bytes (128 KB,
 * the 4 x 33 KB bugs-2 already lets WORLD_HELD take; a save already
 * mallocs every changed chunk's file, up to 361 of them). Past
 * SAVE_PEND_SOFT bytes save_pend_due() asks the game for a save (on the
 * save thread); past SAVE_PEND_HARD, or with the table full, the region
 * file with the most held chunks is written at once (on the game's
 * thread, one write for all of them). */
#define SAVE_PEND_MAX 64
#define SAVE_PEND_SOFT (64 * 1024)
#define SAVE_PEND_HARD (128 * 1024)

typedef struct {
    int cx, cz;
    uint8_t *data;   /* malloc()ed, as save_chunk_pack() makes it */
    size_t n;
    uint32_t legacy; /* v0.3.1 files to fold in (save_region_claim()) */
} SavePend;

typedef struct {
    SavePend e[SAVE_PEND_MAX];
    int n;
    size_t bytes;
} SavePendTable;

struct SaveWorld;


void save_pend_init(SavePendTable *t);

/* Hold chunk (cx, cz)'s file (n bytes of data, copied) for sw, in place of
 * any held before; false if it could be neither held nor written. */
bool save_pend_put(struct SaveWorld *sw, const uint8_t *data, size_t n, int cx, int cz);

/* The held copy of chunk (cx, cz) unpacked into c; false if none. */
bool save_pend_read(const struct SaveWorld *sw, Chunk *c, int cx, int cz);

/* Chunk (cx, cz)'s held copy, if any, given up (a newer one is written). */
void save_pend_drop(struct SaveWorld *sw, int cx, int cz);

/* The v0.3.1 files the held copy of (cx, cz) was to fold in (0: none
 * held), for a newer write of it to fold in instead. */
uint32_t save_pend_legacy(const struct SaveWorld *sw, int cx, int cz);

/* Entry i out of t, not freed: a save job has its data now. */
void save_pend_out(SavePendTable *t, int i);

/* A chunk file a save took from here and could not write, held again
 * (data, malloc()ed, is taken) unless a newer one is held now. */
void save_pend_back(struct SaveWorld *sw, int cx, int cz, uint8_t *data, size_t n,
                    uint32_t legacy);

/* Held past SAVE_PEND_SOFT: a save soon, please. */
bool save_pend_due(const struct SaveWorld *sw);

/* Write every held chunk (one write per region file); false if any could
 * not be (those stay held). */
bool save_pend_flush(struct SaveWorld *sw);

/* Give up everything held (after save_pend_flush()). */
void save_pend_free(SavePendTable *t);

#endif
