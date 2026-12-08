#include "block.h"
#include "survive_world.h"
#include "test.h"

/* bugs-1: the drops of one world wait, kept, while the player is in the
 * other (survive_world_move_drops()), so a death below leaves its drops
 * where the player died and the overworld's are not lost at a crossing. */
void test_drop_dim(void)
{
    SurviveWorld *sw = &g_survive_world;

    survive_world_reset();
    dropped_pop(&sw->dropped, 1.5f, 70.0f, 1.5f, BLOCK_DIRT, 3); /* the overworld's */
    survive_world_move_drops(DIM_HOME, DIM_UNDER);
    CHECK_EQ_INT(dropped_live(&sw->dropped), 0); /* now below: none there yet */
    dropped_pop(&sw->dropped, 40.5f, 20.0f, 40.5f, BLOCK_STONE, 5); /* died below */
    survive_world_move_drops(DIM_UNDER, DIM_HOME);
    CHECK_EQ_INT(dropped_live(&sw->dropped), 1); /* back up: the overworld's own */
    CHECK_EQ_INT(sw->dropped.d[0].id, BLOCK_DIRT);
    CHECK_EQ_INT(sw->dropped.d[0].count, 3);
    survive_world_move_drops(DIM_HOME, DIM_UNDER);
    CHECK_EQ_INT(dropped_live(&sw->dropped), 1); /* down again: the death's drop is still there */
    CHECK_EQ_INT(sw->dropped.d[0].id, BLOCK_STONE);
    CHECK_EQ_INT(sw->dropped.d[0].count, 5);
    CHECK_NEAR(sw->dropped.d[0].x, 40.5f, 0.01f);
    survive_world_reset(); /* a new world starts with neither */
    survive_world_move_drops(DIM_HOME, DIM_UNDER);
    CHECK_EQ_INT(dropped_live(&sw->dropped), 0);
    survive_world_move_drops(DIM_UNDER, DIM_HOME);
    CHECK_EQ_INT(dropped_live(&sw->dropped), 0);
}
