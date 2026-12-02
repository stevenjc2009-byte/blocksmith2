#include "achieve.h"
#include "stats.h"
#include "survive_world.h"

/* mp-: survive_world.h. */

SurviveWorld g_survive_world;

void survive_world_reset(void)
{
    SurviveWorld *sw = &g_survive_world;

    dropped_init(&sw->dropped);
    mine_init(&sw->mine);
    fish_init(&sw->fish, SURVIVE_FISH_SEED);
    sw->lava_wait = 0.0f;
    sw->crack_lit = false;
    stats_init(stats_live());
    achieve_init(achieve_live());
}
