#include <string.h>

#include "block.h"
#include "blocktex.h"
#include "light_sky.h"
#include "mine.h"
#include "test.h"
#include "under.h"
#include "under_blk.h"
#include "under_portal.h"
#include "world.h"

/* und- group (row 9-21): the underworld's ground (under.h), its sky, its
 * blocks, and the rift's frame and timer (under_portal.h). */

static Chunk s_a, s_b;
static World s_w;

/* Ceiling and floor whole, a lava sea, open caverns over it, only the
 * group's blocks (and air and lava), the same for the same seed. */
static void ground(void)
{
    int cx, cz, x, y, z, shut = 1, odd = 0, lava_air = 0;
    long open = 0, lava = 0, all = 0, ash = 0, ember = 0;

    for (cz = -2; cz <= 2; cz++)
        for (cx = -2; cx <= 2; cx++) {
            under_gen_chunk(&s_a, 2026u, cx, cz);
            for (y = 0; y < WORLD_HEIGHT; y++)
                for (z = 0; z < CHUNK_SIZE; z++)
                    for (x = 0; x < CHUNK_SIZE; x++) {
                        int b = s_a.blocks[y][z][x];

                        if ((y <= UNDER_FLOOR_TOP || y >= UNDER_CEIL_BOTTOM) && b != BLOCK_CINDERROCK)
                            shut = 0;
                        if (b != BLOCK_AIR && b != BLOCK_LAVA && b != BLOCK_CINDERROCK &&
                            b != BLOCK_ASHSAND && b != BLOCK_EMBERGLOW && b != BLOCK_OBSIDIAN && !block_is_chest(b))
                            odd++;
                        if (b == BLOCK_AIR && y <= UNDER_LAVA_Y) /* WORLD-4: lava over it only in a lake (test_loot.c) */
                            lava_air++;
                        lava += b == BLOCK_LAVA;
                        ash += b == BLOCK_ASHSAND;
                        ember += b == BLOCK_EMBERGLOW;
                        if (y > UNDER_LAVA_Y && y < UNDER_CEIL_BOTTOM) {
                            open += b == BLOCK_AIR;
                            all++;
                        }
                    }
        }
    CHECK_EQ_INT(shut, 1);     /* a closed ceiling and floor: no sky anywhere */
    CHECK_EQ_INT(odd, 0);
    CHECK_EQ_INT(lava_air, 0); /* never air under the sea's top */
    CHECK_EQ_INT(lava > 25L * 256L, 1);
    CHECK_EQ_INT(open * 100 > all * 10 && open * 100 < all * 80, 1); /* caverns, not a void */
    CHECK_EQ_INT(ash > 0 && ember > 0, 1);
    /* The same again; another seed, other ground. */
    under_gen_chunk(&s_a, 7u, 3, -1);
    under_gen_chunk(&s_b, 7u, 3, -1);
    CHECK_EQ_INT(memcmp(s_a.blocks, s_b.blocks, sizeof s_a.blocks), 0);
    under_gen_chunk(&s_b, 8u, 3, -1);
    CHECK_EQ_INT(memcmp(s_a.blocks, s_b.blocks, sizeof s_a.blocks) != 0, 1);
    /* The world loads it below, its own ground above. */
    test_world_small(&s_w, 7u);
    CHECK_EQ_INT(s_w.dim, UNDER_OVER);
    CHECK_EQ_INT(memcmp(test_slot_chunk(&s_w, 1, 1)->blocks, s_a.blocks, sizeof s_a.blocks) != 0, 1);
    s_w.dim = UNDER_BELOW;
    world_load(&s_w, 3, -1);
    under_gen_chunk(&s_a, 7u, 3, -1);
    CHECK_EQ_INT(memcmp(test_slot_chunk(&s_w, 3, -1)->blocks, s_a.blocks, sizeof s_a.blocks), 0);
    CHECK_EQ_INT(light_sky_world(&s_w, 50, 60, -10), LIGHT_SKY); /* the haze lights every cell */
    s_w.dim = UNDER_OVER;
}

/* Below: no sun, moon, clouds, rain or day cycle, a dim red light. */
static void sky(void)
{
    UnderSky a, b;
    int i;

    under_sky(UNDER_BELOW, 0.25f, 0.0f, &a);
    under_sky(UNDER_BELOW, 0.75f, 1.0f, &b);
    CHECK_EQ_INT(a.sky || a.clouds || a.rain || a.look.sun_shown || a.look.moon_shown, 0);
    CHECK_EQ_INT(b.sky || b.clouds || b.rain || b.look.sun_shown || b.look.moon_shown, 0);
    CHECK_EQ_INT(a.look.clear == b.look.clear, 1); /* noon and midnight, dry and storm: the same */
    for (i = 0; i < 3; i++)
        CHECK_NEAR(a.look.light_rgb[i], b.look.light_rgb[i], 0.0001f);
    CHECK_EQ_INT(a.look.light_rgb[0] > a.look.light_rgb[2] && a.look.light < 0.8f, 1); /* red, dim */
    CHECK_EQ_INT(a.fog < SKY_FOG_START, 1); /* the haze is closer than the fog above */
    /* Above: the sky as before, the day turning. */
    under_sky(UNDER_OVER, 0.25f, 0.0f, &a);
    under_sky(UNDER_OVER, 0.75f, 1.0f, &b);
    CHECK_EQ_INT(a.sky && a.clouds && a.rain, 1);
    CHECK_EQ_INT(a.look.clear != b.look.clear, 1);
}

/* The four blocks: tiles in +160 .., what breaks them. */
static void blocks(void)
{
    int b;

    CHECK_EQ_INT(BLOCK_COUNT <= 256, 1);
    CHECK_EQ_INT(BLOCK_EMBERGLOW + 1, BLOCK_EMERALD_ORE); /* vil-: one more at the end */
    CHECK_EQ_INT(BLOCK_EMERALD_ORE + 1, BLOCK_PUMPKIN_STEM); /* mel-: the stems follow */
    CHECK_EQ_INT(BLOCK_STEM_LAST + 1, BLOCK_POLISHED_STONE); /* the v0.4.0 blocks follow (test_more_blk.c) */
    for (b = BLOCK_RIFT; b <= BLOCK_EMBERGLOW; b++) {
        int t = block_face_tile(b, 0);

        CHECK_EQ_INT(t >= TILE_SPARE_FIRST + 160 && t < TILE_SPARE_FIRST + 200, 1);
    }
    CHECK_EQ_INT(block_solid(BLOCK_RIFT), 0);
    CHECK_EQ_INT(block_solid(BLOCK_CINDERROCK) && block_solid(BLOCK_ASHSAND) && block_solid(BLOCK_EMBERGLOW), 1);
    CHECK_EQ_INT(block_emits_light(BLOCK_RIFT), 1);
    CHECK_EQ_INT(mine_time(BLOCK_RIFT) < 0.0f, 1); /* never dug: break the frame instead */
    CHECK_EQ_INT(mine_time(BLOCK_CINDERROCK) > 0.0f, 1);
}

/* A frame round (0, 40, 0) along axis, doorway at u 0..1, v 0..2. */
static void frame(int axis, int skip_u, int skip_v)
{
    UnderGate g = { { 0, 40, 0 }, axis };
    int u, v, c[3];

    for (v = -1; v <= UNDER_GATE_H; v++)
        for (u = -1; u <= UNDER_GATE_W; u++) {
            bool in = u >= 0 && u < UNDER_GATE_W && v >= 0 && v < UNDER_GATE_H;

            under_gate_cell(&g, u, v, c);
            world_set(&s_w, c[0], c[1], c[2], in || (u == skip_u && v == skip_v) ? BLOCK_AIR : BLOCK_OBSIDIAN);
        }
}

static int rifts(void)
{
    int x, y, z, n = 0;

    for (y = 38; y < 46; y++)
        for (z = -3; z <= 3; z++)
            for (x = -3; x <= 3; x++)
                n += world_get(&s_w, x, y, z) == BLOCK_RIFT;
    return n;
}

/* Lava in a whole frame lights it; one block short (a corner too) does not. */
static void lighting(void)
{
    int axis;

    for (axis = 0; axis < 2; axis++) {
        test_world_cleared(&s_w);
        frame(axis, 99, 99);
        world_set(&s_w, axis == 0 ? 1 : 0, 41, axis == 1 ? 1 : 0, BLOCK_LAVA);
        CHECK_EQ_INT(under_portal_light(&s_w, axis == 0 ? 1 : 0, 41, axis == 1 ? 1 : 0), 1);
        CHECK_EQ_INT(rifts(), UNDER_GATE_W * UNDER_GATE_H);
        /* A corner missing. */
        test_world_cleared(&s_w);
        frame(axis, 2, 3);
        world_set(&s_w, 0, 40, 0, BLOCK_LAVA);
        CHECK_EQ_INT(under_portal_light(&s_w, 0, 40, 0), 0);
        CHECK_EQ_INT(rifts(), 0);
        /* A side block missing. */
        test_world_cleared(&s_w);
        frame(axis, -1, 1);
        world_set(&s_w, 0, 40, 0, BLOCK_LAVA);
        CHECK_EQ_INT(under_portal_light(&s_w, 0, 40, 0), 0);
        CHECK_EQ_INT(rifts(), 0);
    }
    /* Lava outside the doorway lights nothing. */
    test_world_cleared(&s_w);
    frame(0, 99, 99);
    world_set(&s_w, 5, 40, 0, BLOCK_LAVA);
    CHECK_EQ_INT(under_portal_light(&s_w, 5, 40, 0), 0);
    /* A built gate is found whole and lit. */
    {
        UnderGate g = { { 4, 50, -6 }, 1 }, f;

        test_world_cleared(&s_w);
        under_gate_build(&s_w, &g);
        CHECK_EQ_INT(under_gate_find(&s_w, 4, 52, -5, &f), 1);
        CHECK_EQ_INT(f.at[0] == 4 && f.at[1] == 50 && f.at[2] == -6 && f.axis == 1, 1);
        CHECK_EQ_INT(under_in_rift(&s_w, 4.5f, 50.0f, -5.0f), 1);
        CHECK_EQ_INT(under_in_rift(&s_w, 6.5f, 50.0f, -5.0f), 0);
    }
}

/* About 3 s in the rift crosses; stepping out starts again; after
 * crossing, not again till the player has stepped out. */
static void timer(void)
{
    UnderTimer t;
    int i, fired = 0;

    under_timer_init(&t);
    for (i = 0; i < 89; i++) /* 2.97 s */
        fired += under_timer_step(&t, true, 1.0f / 30.0f);
    CHECK_EQ_INT(fired, 0);
    for (i = 0; i < 3; i++)
        fired += under_timer_step(&t, true, 1.0f / 30.0f);
    CHECK_EQ_INT(fired, 1);
    for (i = 0; i < 300; i++) /* standing on in the far rift */
        fired += under_timer_step(&t, true, 1.0f / 30.0f);
    CHECK_EQ_INT(fired, 1);
    under_timer_step(&t, false, 1.0f / 30.0f);
    for (i = 0; i < 60; i++)
        fired += under_timer_step(&t, true, 1.0f / 30.0f);
    under_timer_step(&t, false, 1.0f / 30.0f); /* out after 2 s: starts again */
    for (i = 0; i < 60; i++)
        fired += under_timer_step(&t, true, 1.0f / 30.0f);
    CHECK_EQ_INT(fired, 1);
    for (i = 0; i < 40; i++)
        fired += under_timer_step(&t, true, 1.0f / 30.0f);
    CHECK_EQ_INT(fired, 2);
}

void test_underworld(void)
{
    ground();
    sky();
    blocks();
    lighting();
    timer();
}
