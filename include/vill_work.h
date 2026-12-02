#ifndef VILL_WORK_H
#define VILL_WORK_H

#include <stdbool.h>

#include "creature.h"
#include "vill.h"
#include "world.h"

/* vil- group: a villager's job comes from a work block near its home.
 *
 *   VILL_GROWER  hay bale          VILL_SCRIBE  bookshelf
 *   VILL_FORGER  a furnace         VILL_HERDER  wool, any colour
 *
 * A villager looks at the blocks within VILL_WORK_REACH of the cell inside
 * its doorway (its own spot if there is no village plan), VILL_WORK_DOWN
 * below to VILL_WORK_UP above the floor. Every work block there goes to the
 * nearest villager who has it in reach, nearest pair first, one villager to
 * a block; the job is that block's. A villager left without a block is
 * jobless (VILL_JOBLESS: it cannot trade) and takes a job again when one is
 * placed in its reach or the one it had is broken. A villager whose land
 * is not all loaded keeps what it has. Village generation puts one work
 * block in each house (village_apply()), the n-th doored house's the one
 * of vill_house_job(). */

#define VILL_WORK_REACH 4
#define VILL_WORK_UP 3
#define VILL_WORK_DOWN 1
#define VILL_JOB_EVERY 1.0f /* seconds between looks (vills_step()) */

/* The job a block is the work block of, -1 if it is none. */
int vill_work_job(int block);

/* The block village generation puts down for job. */
int vill_work_block(int job);

/* Give every villager of cs the job its nearest free work block asks for
 * (see above). */
void vills_assign(Creatures *cs, const World *w);

#endif
