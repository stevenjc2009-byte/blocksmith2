#include "bgjob.h"
#include "save_achieve.h"
#include "save_boxes.h"
#include "save_creatures.h"
#include "save_job.h"
#include "save_map.h"
#include "save_stats.h"
#include "save_signs.h"
#include "save_vehicles.h"
#include "savebg.h"
#include "survive_ride.h"
#include "under_link.h"

/* The game's saves on a second thread (savebg.h). */

static SaveJob s_job;
static SaveJobStore s_hz;
static bool s_mine; /* the job started on bgjob.h's thread is a save */

static int run_job(void *arg)
{
    return save_job_run(arg);
}

void savebg_rebind(World *w, Creatures *cs, SaveWorld *sw)
{
    SaveWorld *here = save_here(sw); /* und-: the underworld's folder while there */

    save_job_store_init(&s_hz, &here->store, &here->saved, bgjob_wait);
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
    save_stats_read(sw, stats_live()); /* row 7-06: likewise; a bad one is all 0 */
    save_achieve_load(sw, achieve_live()); /* row 7-07: likewise; none = an old world, counts met earn quietly */
}

/* The files after save_job_take()'s. */
static void add_rest(World *w, SaveWorld *sw)
{
    save_map_job_add(&s_job, w->map, sw); /* row 7-04: map.dat goes with the rest */
    save_stats_job_add(&s_job, stats_live(), sw); /* row 7-06: and stats.dat */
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

    if (s_mine) {
        bgjob_wait();
        savebg_poll(w, &ok);
    }
    s_job.n = 0;
    s_job.failed = 0;
    save_job_take_dim(&s_job, w, cs, survive_rides(), save_here(sw));
    save_signs_job_add(&s_job, &w->signs, save_here(sw));
    save_job_run(&s_job);
    return save_job_end(&s_job, w);
}
