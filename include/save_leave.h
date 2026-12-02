#ifndef SAVE_LEAVE_H
#define SAVE_LEAVE_H

#include <stdbool.h>

#include "creature.h"
#include "ride.h"
#include "save.h"
#include "save_job.h"
#include "world.h"

/* cross- (12-02): the world left by rift saved on the save thread. The
 * game's thread packs the files (save_leave_take(): the world's changed
 * chunks, boxes, animals, rides and signs, in here's folder, as they stand
 * at that moment, so crossing at once changes nothing the job holds), the
 * thread writes them (save_job_run()), and save_leave_end() finishes the
 * job back on the game's thread. Pure C: the PC tests run it. */

/* j emptied, then the dimension's files added to it. here is save_here(sw)
 * of the world being left, taken before under_switch(). */
void save_leave_take(SaveJob *j, World *w, const Creatures *cs, const Rides *rides, SaveWorld *here);

/* After save_job_run(): a chunk file that was not written is written again
 * from the bytes the job holds (the world now loaded is the other one, so
 * its slots are not touched, as save_job_end() would), then the job is
 * freed. True if every file is on disk. */
bool save_leave_end(SaveJob *j);

#endif
