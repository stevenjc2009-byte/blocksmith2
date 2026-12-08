#include <stdio.h>
#include <string.h>

#include "block.h"
#include "sky.h"
#include "test.h"
#include "test_dim1.h"
#include "under.h"
#include "under_link.h"
#include "weather.h"

/* DIM-1: the dimension table. These pin what the underworld did before the
 * table (a two-value World.dim): an under.dat written then reads the same,
 * the sky above and the haze below look the same, and a crossing lands
 * where it did. Values taken from the code before DIM-1. */

static bool same(const UnderGate *a, const UnderGate *b)
{
    return a->at[0] == b->at[0] && a->at[1] == b->at[1] && a->at[2] == b->at[2] && a->axis == b->axis;
}

/* An under.dat as v0.3/v0.4 wrote it (version 1, 52 bytes): below, linked,
 * over (-300, 64, 12) along z, below (-301, 30, 9) along x. */
static const uint8_t k_v1[52] = {
    0x42, 0x53, 0x32, 0x55, 0x01, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0xD4, 0xFE,
    0xFF, 0xFF, 0x40, 0x00, 0x00, 0x00, 0x0C, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0xD3, 0xFE, 0xFF, 0xFF,
    0x1E, 0x00, 0x00, 0x00, 0x09, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xAB, 0xE4, 0x96, 0x49,
};

static void old_link(void)
{
    UnderGate over = { { -300, 64, 12 }, 1 }, below = { { -301, 30, 9 }, 0 };
    UnderLink l;
    uint8_t bad[52];

    memset(&l, 0, sizeof l);
    CHECK_EQ_INT(under_link_unpack(k_v1, sizeof k_v1, &l), 1);
    CHECK_EQ_INT(l.dim, UNDER_BELOW);
    CHECK_EQ_INT(l.pair[UNDER_BELOW].linked, 1);
    CHECK_EQ_INT(same(&l.pair[UNDER_BELOW].over, &over) && same(&l.pair[UNDER_BELOW].below, &below), 1);
    memcpy(bad, k_v1, sizeof bad);
    bad[30] ^= 1; /* its CRC no longer holds */
    CHECK_EQ_INT(under_link_unpack(bad, sizeof bad, &l), 0);
}

static bool same_look(const SkyLook *a, const SkyLook *b)
{
    return memcmp(a, b, sizeof *a) == 0;
}

static void old_sky(void)
{
    static const float ts[] = { 0.0f, 0.3f, 0.5f, 0.77f, 3.2f };
    UnderSky u;
    SkyLook l;
    unsigned i;

    for (i = 0; i < sizeof ts / sizeof ts[0]; i++) {
        memset(&u, 0, sizeof u);
        memset(&l, 0, sizeof l);
        under_sky(UNDER_OVER, ts[i], 0.4f, &u);
        sky_look(ts[i], &l);
        weather_sky(&l, 0.4f);
        CHECK_EQ_INT(same_look(&u.look, &l), 1);
        CHECK_EQ_INT(u.sky && u.clouds && u.rain, 1);
        CHECK_NEAR(u.fog, SKY_FOG_START, 0.0001f);
        under_sky(UNDER_BELOW, ts[i], 0.9f, &u);
        CHECK_EQ_INT((int)u.look.clear, (int)0x3C100CFFu);
        CHECK_NEAR(u.look.light, 0.62f, 0.0001f);
        CHECK_NEAR(u.look.light_rgb[1], 0.62f * 0.55f, 0.0001f);
        CHECK_NEAR(u.look.light_rgb[2], 0.62f * 0.45f, 0.0001f);
        CHECK_NEAR(u.look.sun[1], -1.0f, 0.0001f);
        CHECK_EQ_INT(u.sky || u.clouds || u.rain || u.look.sun_shown || u.look.moon_shown, 0);
        CHECK_NEAR(u.fog, 0.25f, 0.0001f);
    }
}

static World s_w;

/* Down by a rift on seed 2026's land and home: the new rift below at the
 * height the code chose before the table. */
static void old_crossing(void)
{
    UnderGate home = { { 37, 90, -21 }, 1 }, g;
    float pos[3];
    int i, k;

    under_reset();
    world_release(&s_w);
    world_init(&s_w, 2026);
    for (k = -1; k <= 1; k++)
        for (i = -1; i <= 1; i++)
            world_load(&s_w, 2 + i, -2 + k);
    under_gate_build(&s_w, &home);
    CHECK_EQ_INT(under_switch(&s_w, NULL, UNDER_BELOW), 1);
    under_arrive(&s_w, &home, pos);
    CHECK_NEAR(pos[0], 37.5f, 0.001f); /* (before the table: 37.5 59 -20) */
    CHECK_NEAR(pos[1], 59.0f, 0.001f);
    CHECK_NEAR(pos[2], -20.0f, 0.001f);
    CHECK_EQ_INT(s_w.dim, UNDER_BELOW);
    CHECK_EQ_INT(under_gate_at(&s_w, pos[0], pos[1], pos[2], &g), 1);
    CHECK_EQ_INT(under_switch(&s_w, NULL, UNDER_OVER), 1);
    under_arrive(&s_w, &g, pos);
    CHECK_EQ_INT(s_w.dim, UNDER_OVER);
    CHECK_NEAR(pos[0], 37.5f, 0.001f);
    CHECK_NEAR(pos[1], 90.0f, 0.001f);
    CHECK_NEAR(pos[2], -20.0f, 0.001f);
    /* A new rift above, for a rift below never paired (the seed's ground). */
    under_reset();
    world_release(&s_w);
    world_init(&s_w, 2026);
    under_switch(&s_w, NULL, UNDER_BELOW);
    for (k = -1; k <= 1; k++)
        for (i = -1; i <= 1; i++)
            world_load(&s_w, i, k);
    g.at[0] = 5, g.at[1] = 40, g.at[2] = 6, g.axis = 0;
    under_gate_build(&s_w, &g);
    under_switch(&s_w, NULL, UNDER_OVER);
    under_arrive(&s_w, &g, pos);
    CHECK_NEAR(pos[0], 6.0f, 0.001f); /* (before the table: 6 46 6.5) */
    CHECK_NEAR(pos[1], 46.0f, 0.001f);
    CHECK_NEAR(pos[2], 6.5f, 0.001f);
    CHECK_EQ_INT(s_w.dim, UNDER_OVER);
    under_reset();
    world_release(&s_w);
}

void test_dim_table(void)
{
    old_link();
    old_sky();
    old_crossing();
    test_dim_parts(k_v1, sizeof k_v1);
}

void test_dim1(void)
{
    test_dim_table();
    test_dim_gates();
    test_dim_banner();
    test_dim_spawn();
    test_dim_weather();
    test_dim_story();
    test_dim_crop();
    test_dim_glass();
    test_dim_glass_cross();
}
