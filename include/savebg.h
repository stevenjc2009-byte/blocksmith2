#ifndef SAVEBG_H
#define SAVEBG_H

#include <stdbool.h>

#include "creature.h"
#include "save.h"
#include "world.h"

/* The game's saves (fix batch, problem 5): SAVE and the autosave write
 * their files on bgjob.h's thread while the game goes on (save_job.h);
 * the lid, HOME, START and a new world save on the spot, as before, after
 * waiting for any save still being written. 3DS only. */

/* Give w its store: sw's, wrapped so that a chunk is never read or written
 * while a save may be writing its file (save_job_store_init()); read its
 * chests' boxes.dat into w and its creatures.dat into cs (row 6-01). */
void savebg_init(World *w, Creatures *cs, SaveWorld *sw);

/* Start a save of w and its animals cs (sw NULL: it has no folder) on
 * the thread. False, and
 * nothing is done, while the last one is still to be collected
 * (savebg_poll()). */
/* und- (row 9-21): the files of the world the player is leaving by rift
 * (chunks, boxes, animals, rides, signs, in save_here(sw)'s folder) packed
 * on the spot and written on the save thread (cross-, save_leave.h; a save
 * still being written is waited for first, here and before the way back, so
 * a folder is never read or written twice at once); then, after under_switch(), savebg_rebind() gives w the
 * store of the world arrived in and reads those files from its folder.
 * savebg_init() is under_open() and savebg_rebind(), then the files kept
 * in sw's own folder (the map, stats and achievements). */
bool savebg_leave(World *w, const Creatures *cs, SaveWorld *sw);
void savebg_rebind(World *w, Creatures *cs, SaveWorld *sw);

bool savebg_start(World *w, const Creatures *cs, SaveWorld *sw, const SaveInfo *info,
                  const SaveSettings *s);

/* A save started earlier has been written: true once, its result in *ok.
 * Chunks it could not write are marked changed again. */
bool savebg_poll(World *w, bool *ok);

/* Save on the spot, once any save being written is done. True only if
 * every file was written (false with no folder). */
bool savebg_now(World *w, const Creatures *cs, SaveWorld *sw, const SaveInfo *info,
                const SaveSettings *s);

#endif
