#include <string.h>

#include "block.h"
#include "dim.h"
#include "farm.h"
#include "test.h"
#include "test_dim1.h"
#include "under.h"

/* DIM-9: each row says whether the weather reaches it. Home's sky darkens
 * and rains; the underworld stays dry: its haze never rains, and rain
 * above no longer waters its farmland. Each row's light is DIM-1's. */

static World s_w;

static void rows(void)
{
    CHECK_EQ_INT(dim_info(DIM_HOME)->weather, 1);
    CHECK_EQ_INT(dim_info(DIM_UNDER)->weather, 0);
}

static void skies(void)
{
    UnderSky dry, wet;

    under_sky(DIM_HOME, 0.5f, 0.0f, &dry);
    under_sky(DIM_HOME, 0.5f, 1.0f, &wet);
    CHECK_EQ_INT(wet.rain && wet.clouds && wet.sky, 1);
    CHECK_EQ_INT(wet.look.light < dry.look.light, 1); /* a storm darkens it */
    under_sky(DIM_UNDER, 0.5f, 1.0f, &wet);
    under_sky(DIM_UNDER, 0.5f, 0.0f, &dry);
    CHECK_EQ_INT(wet.rain, 0);
    CHECK_EQ_INT(wet.look.light == dry.look.light && wet.look.clear == dry.look.clear, 1); /* the weather changes nothing */
}

/* Farmland with no water near: rain wets it at home, not below. */
static void farmland(void)
{
    test_world_cleared(&s_w);
    world_set(&s_w, 0, 10, 0, BLOCK_FARMLAND);
    s_w.dim = DIM_HOME;
    CHECK_EQ_INT(farm_wet(&s_w, true, 0, 10, 0), 1);
    CHECK_EQ_INT(farm_wet(&s_w, false, 0, 10, 0), 0);
    s_w.dim = DIM_UNDER;
    CHECK_EQ_INT(farm_wet(&s_w, true, 0, 10, 0), 0);
    world_set(&s_w, 2, 10, 0, BLOCK_WATER); /* water still does */
    CHECK_EQ_INT(farm_wet(&s_w, true, 0, 10, 0), 1);
    s_w.dim = DIM_HOME;
}

void test_dim_weather(void)
{
    rows();
    skies();
    farmland();
}
