#include "test.h"
#include "test_mech.h"

#include "block.h"
#include "fish.h"
#include "mech.h"

/* MECH-16: fish bite sooner in rain and at dawn and dusk, later at night. */

#define DT 0.05f

static World s_w;

static void pond(void)
{
    int x, y, z;

    test_world_cleared(&s_w);
    for (z = -30; z < 30; z++)
        for (x = -30; x < 30; x++)
            for (y = 55; y <= 63; y++)
                world_set(&s_w, x, y, z,
                          y >= 60 && x >= -8 && x <= 8 && z >= -24 && z <= -1 ? BLOCK_WATER : BLOCK_STONE);
}

/* The wait a cast picks, with the bite scale `scale` and the random seed `seed`. */
static float wait_for(float scale, uint32_t seed)
{
    Fish f;
    float fwd[3] = { 0.0f, -0.3f, -0.954f };
    int k;

    fish_init(&f, seed);
    f.scale = scale;
    fish_cast(&f, 0.5f, 66.6f, 4.5f, fwd);
    for (k = 0; k < 400 && f.state != FISH_WAITING; k++)
        fish_step(&f, &s_w, 0.0f, 65.0f, 0.0f, DT);
    return f.state == FISH_WAITING ? f.wait : -1.0f;
}

void test_mech_fish(void)
{
    Fish f;
    float base;

    CHECK_NEAR(fish_bite_scale(false, 0.25f), 1.0f, 0.0001f); /* a clear noon: as it was */
    CHECK_NEAR(fish_bite_scale(true, 0.25f), FISH_SCALE_RAIN, 0.0001f);
    CHECK_NEAR(fish_bite_scale(false, 0.02f), FISH_SCALE_EDGE, 0.0001f); /* just after sunrise */
    CHECK_NEAR(fish_bite_scale(false, 0.98f), FISH_SCALE_EDGE, 0.0001f); /* just before it */
    CHECK_NEAR(fish_bite_scale(false, 0.52f), FISH_SCALE_EDGE, 0.0001f); /* just after sunset */
    CHECK_NEAR(fish_bite_scale(false, 0.75f), FISH_SCALE_NIGHT, 0.0001f);
    CHECK_NEAR(fish_bite_scale(true, 0.5f), FISH_SCALE_RAIN * FISH_SCALE_EDGE, 0.0001f);
    CHECK_NEAR(fish_bite_scale(false, 0.4f), 1.0f, 0.0001f); /* late afternoon */
    fish_init(&f, 1u);
    CHECK_NEAR(f.scale, 1.0f, 0.0001f); /* a new line waits as it did */
    pond();
    base = wait_for(1.0f, 7u);
    CHECK_EQ_INT(base >= FISH_WAIT_MIN && base <= FISH_WAIT_MAX, 1);
    CHECK_NEAR(wait_for(FISH_SCALE_RAIN, 7u), base * FISH_SCALE_RAIN, 0.002f);
    CHECK_NEAR(wait_for(FISH_SCALE_NIGHT, 7u), base * FISH_SCALE_NIGHT, 0.002f);
    CHECK_NEAR(wait_for(1.0f, 7u), base, 0.0001f);
    mech_init(mech_live());
    CHECK_EQ_INT(mech_live()->rain, 0);
    mech_rain(mech_live(), true);
    CHECK_EQ_INT(mech_live()->rain, 1);
    mech_init(mech_live());
    CHECK_EQ_INT(mech_live()->rain, 0);
}
