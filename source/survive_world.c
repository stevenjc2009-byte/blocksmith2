#include "achieve.h"
#include "armor.h"
#include "mech.h"
#include "potion.h"
#include "stats.h"
#include "survive_world.h"
#include "waypoint.h"

/* mp-: survive_world.h. */

SurviveWorld g_survive_world;

void survive_world_reset(void)
{
    SurviveWorld *sw = &g_survive_world;
    int k;

    dropped_init(&sw->dropped);
    for (k = 0; k < DIM_COUNT; k++)
        dropped_init(&sw->parked[k]);
    mine_init(&sw->mine);
    fish_init(&sw->fish, SURVIVE_FISH_SEED);
    sw->lava_wait = 0.0f;
    sw->crack_lit = false;
    stats_init(stats_live());
    achieve_init(achieve_live());
    armor_init(armor_live()); /* PLAY-1: nothing worn in a new world */
    mech_init(mech_live()); /* MECH: no safety window, no sickness, nothing eaten */
    potion_clear(potion_live()); /* PLAY-8: no potion working */
    arrows_init(&sw->arrows); /* PLAY-2: none in the air */
    fires_init(&sw->fires); /* PLAY-3: nothing burning, the player not on fire */
    sw->burning = sw->burn_wait = 0.0f;
    waypoints_clear(waypoints_live()); /* UI-1: none until waypoints.dat or the server tells */
}

void survive_world_move_drops(int from, int to)
{
    SurviveWorld *sw = &g_survive_world;

    if (dim_ok(from))
        sw->parked[from] = sw->dropped;
    if (dim_ok(to) && to != from) {
        sw->dropped = sw->parked[to];
        dropped_init(&sw->parked[to]);
    } else if (!dim_ok(to)) {
        dropped_init(&sw->dropped);
    }
    fires_init(&sw->fires); /* PLAY-3: the fire left behind is put out (its cells are the other world's) */
    sw->burning = sw->burn_wait = 0.0f;
}
