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

/* The game's saves on a second thread (savebg.h). */

static SaveJob s_job;
static SaveJobStore s_hz;
static bool s_mine; /* the job started on bgjob.h's thread is a save */

static int run_job(void *arg)
{
    return save_job_run(arg);
}

void savebg_init(World *w, Creatures *cs, SaveWorld *sw)
{
    save_job_store_init(&s_hz, &sw->store, &sw->saved, bgjob_wait);
    world_set_store(w, &s_hz.store);
    save_boxes_read(sw, &w->boxes); /* row 5-09: none in a new world, or one saved before */
    save_creatures_read(sw, cs);    /* row 6-01: likewise */
    save_vehicles_read(sw, survive_rides()); /* row 6-06c: likewise */
    if (w->map)
        save_map_read(sw, w->map); /* row 7-04: likewise; a bad one is an empty map */
    save_stats_read(sw, stats_live()); /* row 7-06: likewise; a bad one is all 0 */
    save_signs_read(sw, &w->signs); /* row 7-10: likewise; a bad one leaves every sign blank */
    save_achieve_load(sw, achieve_live()); /* row 7-07: likewise; none = an old world, counts met earn quietly */
}

bool savebg_start(World *w, const Creatures *cs, SaveWorld *sw, const SaveInfo *info,
                  const SaveSettings *s)
{
    if (bgjob_started())
        return false;
    save_job_take(&s_job, w, cs, survive_rides(), sw, info, SAVE_ROOT, s);
    save_map_job_add(&s_job, w->map, sw); /* row 7-04: map.dat goes with the rest */
    save_stats_job_add(&s_job, stats_live(), sw); /* row 7-06: and stats.dat */
    save_signs_job_add(&s_job, &w->signs, sw); /* row 7-10: packed here, written on the save thread */
    save_achieve_job_add(&s_job, achieve_live(), sw); /* row 7-07: and achievements.dat */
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
    save_map_job_add(&s_job, w->map, sw); /* row 7-04: map.dat goes with the rest */
    save_stats_job_add(&s_job, stats_live(), sw); /* row 7-06: and stats.dat */
    save_signs_job_add(&s_job, &w->signs, sw); /* row 7-10: packed here, written on the save thread */
    save_achieve_job_add(&s_job, achieve_live(), sw); /* row 7-07: and achievements.dat */
    save_job_run(&s_job);
    return save_job_end(&s_job, w);
}
