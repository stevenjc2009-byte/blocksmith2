#ifndef VILL_H
#define VILL_H

#include <stdbool.h>
#include <stdint.h>

#include "creature.h"
#include "village.h"
#include "world.h"

/* vil- group (roadmap row 9-19): villagers (CREATURE_VILLAGER, creature.h),
 * the people of the villages row 4-05 plans (village.h), in this game's own
 * style: own jobs, own look, own trades (trade.h). Plain C, no 3DS calls,
 * so the PC tests run it; survive_vill.c does the L press.
 *
 * Each village keeps one villager for each of its first VILL_PER_VILLAGE
 * buildings with a doorway (its house, kept in Creature.owner; the job in
 * Creature.collar). vills_keep() looks at a ring of chunks round the
 * player, one a frame, as the pets' keeper does: a chunk holding a
 * village's middle whose plan is made (village_cached(): never planned
 * here), within VILL_MAKE_FAR of the player (and, after the first look
 * round, VILL_NEAR or more away), makes the villager of every house that
 * has none, on the path in front of its doorway, if that land is loaded.
 * No village, no villagers. They are saved with the other animals
 * (save_creatures.h) and nothing takes them away while their land is
 * loaded (creatures_room() gives up only one whose chunk is not).
 *
 * Jobs: VILL_GROWER (green), VILL_FORGER (brown), VILL_SCRIBE (blue),
 * VILL_HERDER (red), each from a work block near the villager's home
 * (vill_work.h); a village is made with one in each house, the houses
 * taking the jobs in turn from a place the village picks.
 *
 * By day (vills_step(), before creatures_think()) a villager wanders as
 * the animals do, and one farther than VILL_ROAM from the village's middle
 * walks back toward it. At night (bed_night()) it walks to the path in
 * front of its doorway, then in through it to the cell inside, and stands
 * still there till morning. The one trading with the player stands still,
 * facing him. */

enum { VILL_GROWER, VILL_FORGER, VILL_SCRIBE, VILL_HERDER, VILL_JOBS };

/* A villager with no work block near its home has no job (the collar
 * nibble's 15, saved as it is; no trades). */
#define VILL_JOBLESS 15

#define VILL_HEALTH 20
#define VILL_PER_VILLAGE 8
#define VILL_RING 3              /* chunks each way round the player's the keeper looks at */
#define VILL_MAKE_FAR 64.0f      /* blocks: a village's middle from the player at most */
#define VILL_NEAR 32.0f          /* ... and, after the first look round, at least */
#define VILL_OWN 48.0f           /* a villager this near (each way) a village's middle is its */
#define VILL_ROAM 28.0f          /* by day, farther than this from the middle walks back */
#define VILL_WALK_SPEED 1.0f     /* blocks a second, going home or back */
#define VILL_AT 0.3f             /* blocks: this near a spot it walks to, it is there */
#define VILL_TRADE_REACH 6.0f    /* the trade panel shuts once the player is farther */
#define VILL_GOING_IN 0x40       /* Creature.pet bit: at night, past its door spot, going in; not saved */
#define VILL_GOING_OUT 0x20      /* Creature.pet bit: in the morning, going out of its door; not saved */

/* Is c a live villager? */
bool vill_is(const Creature *c);

/* A job's name for the trade panel ("GROWER" ..), "" for none; and its
 * outfit's colour (red, green, blue, 0 to 1). */
const char *vill_job_name(int job);
void vill_job_tint(int job, float rgb[3]);

/* The job whose work block village generation puts in the n-th house with a
 * doorway of village p. */
int vill_house_job(const VillagePlan *p, int n);

/* House (an index into p->b) of p: its door spot, the middle of the path
 * cell in front of its doorway (*ox, *oz), and its in spot, the middle of
 * the cell inside the doorway (*ix, *iz). False if it has no doorway. */
bool vill_home(const VillagePlan *p, int house, float *ox, float *oz, float *ix, float *iz);

/* The plan of the village whose region holds (x, z), if made (never planned
 * here); NULL if none. */
const VillagePlan *vill_plan_at(uint32_t seed, float x, float z);

/* How many live villagers there are. */
int vills_live(const Creatures *cs);

/* A new villager of job and house standing at column (x, z) (on its top
 * block, pet_spot()), its own random numbers from rng; NULL if it cannot
 * stand there or there is no room. */
Creature *vill_make(Creatures *cs, const World *w, int x, int z, int job, int house, uint32_t rng);

/* Keep villagers in the villages round the player at (px, pz), once a frame
 * (see above). Returns how many were made. */
int vills_keep(Creatures *cs, const World *w, float px, float pz);

/* dt seconds of the villagers' days and nights (see above), night or day;
 * trading the index of the villager trading with the player at (px, pz),
 * -1 none. */
void vills_step(Creatures *cs, const World *w, bool night, int trading, float px, float pz, float dt);

/* c stands still, facing the player at (px, pz) (vills_step()'s trading
 * one; mp-: a server's, one for each player trading, srv_mob.c). */
void vill_face(Creature *c, float px, float pz);

/* May the player at (px, pz) go on trading with villager i: it is a live
 * villager within VILL_TRADE_REACH? */
bool vill_can_trade(const Creatures *cs, int i, float px, float pz);

#endif
