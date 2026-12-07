#ifndef SAVE_JOB_H
#define SAVE_JOB_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "creature.h"
#include "ride.h"
#include "save.h"
#include "world.h"

/* A save split in two (fix batch, problem 5: a save stopped the game for
 * about 0.2 s of SD card calls). save_job_take() packs every file a save
 * writes into memory, on the game's thread, in one go: the world as it
 * stands at that moment, as a save always took it. save_job_run() then
 * writes those files and touches nothing but the job and the SD card, so
 * a second thread can run it (savebg.c) while the game goes on.
 * save_job_end(), back on the game's thread, marks the chunks whose file
 * could not be written changed again (the next save tries them again, as
 * a save always did) and frees the job. Pure C: the PC tests run it. */

/* Every chunk the world holds, then boxes.dat, creatures.dat,
 * vehicles.dat, world.dat and settings.dat, and map.dat after them
 * (save_map_job_add(), row 7-04), then stats.dat (save_stats_job_add(),
 * row 7-06), signs.dat (save_signs_job_add(), row 7-10) and
 * achievements.dat (save_achieve_job_add(), row 7-07). */
#define SAVE_JOB_FILES (WORLD_SLOTS * WORLD_SLOTS + SAVE_PEND_MAX + 13) /* + held chunks (OPT-14b) + map.dat (7-04), stats.dat (7-06), signs.dat (7-10), achievements.dat (7-07), under.dat (und-), armor.dat (PLAY-1), waypoints.dat (UI-1), prefs.dat (v0.4.0) */

typedef struct {
    char path[SAVE_PATH_MAX];
    unsigned char *data; /* malloc()ed, n bytes */
    size_t n;
    bool chunk;          /* a chunk file, for chunk (cx, cz), to go in region file path (OPT-14) */
    int cx, cz;
    uint32_t legacy;     /* OPT-14: v0.3.1 chunk files to fold in (save_region_claim()) */
    bool written;        /* save_job_run() wrote it */
    struct SaveWorld *pend; /* OPT-14b: taken from pend's held chunks: held again if not written */
} SaveJobFile;

typedef struct {
    SaveJobFile file[SAVE_JOB_FILES]; /* the order they are written in */
    int n;
    int failed; /* files not packed or not written; with no world folder, 1 more */
} SaveJob;

/* Take a save: every changed chunk of w for sw's folder (each noted in
 * sw->saved and no longer marked changed; one with no memory to pack it
 * in is written at once instead, as before), then boxes.dat from w,
 * creatures.dat from cs (row 6-01; none if cs is NULL), vehicles.dat
 * from rides (row 6-06c; none if rides is NULL), world.dat from info,
 * then settings.dat from s in root. sw NULL: the world has no folder, so
 * only settings.dat (and the save counts as failed, as it always has). Call it with no job of sw's being written. */
/* und- (row 9-21): the files of the dimension the world holds, added to j:
 * every changed chunk (noted in here->saved), boxes.dat, creatures.dat (cs
 * not NULL) and vehicles.dat (rides not NULL), all in here's folder.
 * save_job_take() starts with it, for save_here(sw). */
void save_job_take_dim(SaveJob *j, World *w, const Creatures *cs, const Rides *rides, SaveWorld *here);

void save_job_take(SaveJob *j, World *w, const Creatures *cs, const Rides *rides, SaveWorld *sw,
                   const SaveInfo *info, const char *root, const SaveSettings *s);

/* Write the job's files, in order. True if every one was written and
 * nothing failed at take. */
bool save_job_run(SaveJob *j);

/* OPT-14: write each file of j not written yet, the chunks of one region
 * file together in one write of it; returns how many were written now. */
int save_job_write_rest(SaveJob *j);

/* After save_job_run(): mark each chunk whose file was not written changed
 * again, if it is still loaded, then free the job. Returns what
 * save_job_run() did. */
bool save_job_end(SaveJob *j, World *w);

/* A store to give the world while jobs run (world_set_store()): it hands
 * on to inner, but first calls wait() (which returns once no job is being
 * written) before a chunk is saved, and before one is loaded from the SD
 * card (one in saved), so no file is read or written while a job may be
 * writing it. Loading a chunk that never had a file does not wait. */
typedef struct {
    WorldStore store; /* give the world this */
    const WorldStore *inner;
    const SaveChunkSet *saved;
    void (*wait)(void);
    void (*wait_read)(void); /* cross-: if not NULL, called instead of wait() before a load */
} SaveJobStore;

void save_job_store_init(SaveJobStore *h, const WorldStore *inner, const SaveChunkSet *saved,
                         void (*wait)(void));

#endif
