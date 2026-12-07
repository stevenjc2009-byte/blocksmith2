#include "bgjob.h"
#include "save_achieve.h"
#include "save_armor.h"
#include "save_boxes.h"
#include "save_creatures.h"
#include "save_job.h"
#include "save_leave.h"
#include "save_map.h"
#include "save_stats.h"
#include "save_signs.h"
#include "save_vehicles.h"
#include "save_waypoints.h"
#include "savebg.h"
#include "survive_ride.h"
#include "under_link.h"

/* The game's saves on a second thread (savebg.h). */

static SaveJob s_job;
static SaveJobStore s_hz;
static bool s_mine; /* the job started on bgjob.h's thread is a save */
static bool s_leave; /* ...of the world left by rift (cross-), not of the one the player is in */
static bool s_other; /* ...and the store now bound is the other world's (its loads need not wait) */

/* cross-: a chunk load from the card waits for a save of the same world to
 * be written; while a leave is being written the world loaded from is the
 * other one, in another folder, so it need not. */
static void wait_read(void)
{
    if (!s_other)
        bgjob_wait();
}

static int run_job(void *arg)
{
    return save_job_run(arg);
}

void savebg_rebind(World *w, Creatures *cs, SaveWorld *sw)
{
    SaveWorld *here = save_here(sw); /* und-: the underworld's folder while there */

    save_job_store_init(&s_hz, &here->store, &here->saved, bgjob_wait);
    s_hz.wait_read = wait_read;
    s_other = s_mine && s_leave;
    world_set_store(w, &s_hz.store);
    save_boxes_read(here, &w->boxes); /* row 5-09: none in a new world, or one saved before */
    save_creatures_read(here, cs);    /* row 6-01: likewise */
    save_vehicles_read(here, survive_rides()); /* row 6-06c: likewise */
    save_signs_read(here, &w->signs); /* row 7-10: likewise; a bad one leaves every sign blank */
}

void savebg_init(World *w, Creatures *cs, SaveWorld *sw)
{
    under_open(w, sw); /* und-: which world the player is in (no under.dat: the one above) */
    savebg_rebind(w, cs, sw);
    if (w->map)
        save_map_read(sw, w->map); /* row 7-04: likewise; a bad one is an empty map */
    save_waypoints_read(sw, waypoints_live()); /* UI-1: likewise; none = no waypoints */
    save_armor_read(sw, armor_live()); /* PLAY-1: likewise; none = nothing worn */
    save_stats_read(sw, stats_live()); /* row 7-06: likewise; a bad one is all 0 */
    save_achieve_load(sw, achieve_live()); /* row 7-07: likewise; none = an old world, counts met earn quietly */
}

/* The files after save_job_take()'s. */
static void add_rest(World *w, SaveWorld *sw)
{
    save_map_job_add(&s_job, w->map, sw); /* row 7-04: map.dat goes with the rest */
    save_armor_job_add(&s_job, armor_live(), sw); /* PLAY-1: armor.dat */
    save_stats_job_add(&s_job, stats_live(), sw); /* row 7-06: and stats.dat */
    save_waypoints_job_add(&s_job, waypoints_live(), sw); /* UI-1: and waypoints.dat */
    save_signs_job_add(&s_job, &w->signs, sw ? save_here(sw) : NULL); /* row 7-10: packed here, written on the save thread */
    save_achieve_job_add(&s_job, achieve_live(), sw); /* row 7-07: and achievements.dat */
    under_job_add(&s_job, sw); /* und-: and under.dat, once the world has been below */
}

bool savebg_start(World *w, const Creatures *cs, SaveWorld *sw, const SaveInfo *info,
                  const SaveSettings *s)
{
    if (bgjob_started())
        return false;
    save_job_take(&s_job, w, cs, survive_rides(), sw, info, SAVE_ROOT, s);
    add_rest(w, sw);
    s_mine = bgjob_start(run_job, &s_job);
    return s_mine;
}

bool savebg_poll(World *w, bool *ok)
{
    int result;

    if (!s_mine || !bgjob_collect(&result))
        return false;
    s_mine = false;
    if (s_leave) { /* its chunks are not in w now: no slot to mark, a file not written is written again */
        s_leave = s_other = false;
        *ok = save_leave_end(&s_job);
        return !*ok; /* a leave that came out whole is no news */
    }
    *ok = save_job_end(&s_job, w);
    return true;
}

bool savebg_now(World *w, const Creatures *cs, SaveWorld *sw, const SaveInfo *info,
                const SaveSettings *s)
{
    bool ok;

    if (s_mine) {
        bgjob_wait();
        savebg_poll(w, &ok); /* this save writes what that one could not */
    }
    save_job_take(&s_job, w, cs, survive_rides(), sw, info, SAVE_ROOT, s);
    add_rest(w, sw);
    save_job_run(&s_job);
    return save_job_end(&s_job, w);
}

bool savebg_leave(World *w, const Creatures *cs, SaveWorld *sw)
{
    bool ok;

    if (s_mine) { /* the last save is written first: it may be of this very folder */
        bgjob_wait();
        savebg_poll(w, &ok);
    }
    save_leave_take(&s_job, w, cs, survive_rides(), save_here(sw)); /* packed here, now */
    s_leave = bgjob_start(run_job, &s_job); /* written on the thread while the other world loads */
    s_mine = s_leave;
    s_other = false; /* until savebg_rebind() binds the other world's store */
    if (s_leave)
        return true;
    save_job_run(&s_job); /* the thread is taken by a backup or a check: on the spot, as before */
    return save_leave_end(&s_job);
}
