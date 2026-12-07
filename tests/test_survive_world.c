#include "achieve.h"
#include "armor.h"
#include "block.h"
#include "stats.h"
#include "survive_world.h"
#include "test.h"

/* mp-: a new world (or a server game) starts with nothing left from the
 * last: no drops, no block half dug, no fishing line out, no lava wait or
 * cracks' light, the stats and achievements all 0 (survive_world.h). */
void test_survive_world(void)
{
    SurviveWorld *sw = &g_survive_world;
    const float fwd[3] = {0.0f, 0.0f, -1.0f};

    survive_world_reset();
    dropped_pop(&sw->dropped, 1.5f, 70.0f, 1.5f, BLOCK_DIRT, 3);
    sw->mine.active = true;
    sw->mine.done = 0.5f;
    fish_cast(&sw->fish, 0.0f, 70.0f, 0.0f, fwd);
    sw->lava_wait = 2.0f;
    sw->crack_lit = true;
    stats_add(stats_live(), STATS_BROKEN, 7);
    achieve_live()->on = true;
    armor_live()->worn[ARMOR_HEAD] = armor_item(ARMOR_DIAMOND, ARMOR_HEAD); /* PLAY-1 */
    achieve_earn(achieve_live(), ACHIEVE_SLEEP);
    CHECK_EQ_INT(dropped_live(&sw->dropped), 1);
    CHECK_EQ_INT(fish_out(&sw->fish), 1);
    CHECK_EQ_INT(achieve_has(achieve_live(), ACHIEVE_SLEEP), 1);

    survive_world_reset();
    CHECK_EQ_INT(dropped_live(&sw->dropped), 0);
    CHECK_EQ_INT(sw->mine.active, 0);
    CHECK_NEAR(sw->mine.done, 0.0f, 0.0001f);
    CHECK_EQ_INT(fish_out(&sw->fish), 0);
    CHECK_NEAR(sw->lava_wait, 0.0f, 0.0001f);
    CHECK_EQ_INT(sw->crack_lit, 0);
    CHECK_EQ_INT((int)stats_live()->n[STATS_BROKEN], 0);
    CHECK_EQ_INT(achieve_has(achieve_live(), ACHIEVE_SLEEP), 0);
    CHECK_EQ_INT(achieve_live()->on, 0);
    CHECK_EQ_INT(armor_total(armor_live()), 0); /* PLAY-1: a new world starts bare */
}
