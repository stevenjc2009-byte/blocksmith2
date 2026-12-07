#include <math.h>
#include <stdbool.h>

#include "block.h"
#include "light.h"
#include "particles.h"
#include "ripple.h"
#include "test.h"
#include "weather.h"

/* LIGHT-14 (ripple.h). */

#define DT 0.05f
#define FLOOR 10 /* the stone floor's y: tops at FLOOR + 1 */

static World s_w;
static Particles s_ps;

/* A seed whose ground round (0, 0) is warm and wet (or all dry). */
static uint32_t seed_like(bool dry)
{
    uint32_t s;
    int dx, dz, ok;

    for (s = 1; s < 20000; s++) {
        ok = 1;
        for (dz = -WEATHER_RADIUS; dz <= WEATHER_RADIUS && ok; dz++)
            for (dx = -WEATHER_RADIUS; dx <= WEATHER_RADIUS && ok; dx++)
                ok = dry ? weather_dry(s, dx, dz) : !weather_cold(s, dx, dz) && !weather_dry(s, dx, dz);
        if (ok)
            return s;
    }
    return 0;
}

/* A seed where snow falls (not rain) on the whole floor round (0, 0). */
static uint32_t seed_snowy(void)
{
    uint32_t s;
    int dx, dz, ok;

    for (s = 1; s < 20000; s++) {
        ok = 1;
        for (dz = -WEATHER_RADIUS; dz <= WEATHER_RADIUS && ok; dz++)
            for (dx = -WEATHER_RADIUS; dx <= WEATHER_RADIUS && ok; dx++)
                ok = weather_snows(s, dx, dz, FLOOR + 1) && !weather_dry(s, dx, dz);
        if (ok)
            return s;
    }
    return 0;
}

static void floor_world(uint32_t seed)
{
    int cx, cz, x, z;

    test_world_cleared(&s_w);
    for (cz = SMALL_MIN; cz < SMALL_MIN + SMALL_CHUNKS; cz++)
        for (cx = SMALL_MIN; cx < SMALL_MIN + SMALL_CHUNKS; cx++)
            for (z = 0; z < CHUNK_SIZE; z++)
                for (x = 0; x < CHUNK_SIZE; x++)
                    test_slot_chunk(&s_w, cx, cz)->blocks[FLOOR][z][x] = BLOCK_STONE;
    s_w.seed = seed;
}

/* Ripples made in `secs` of rain of strength s round (x, z). */
static int rain(Ripples *r, float s, float x, float z, float secs)
{
    float done;
    int n = 0;

    for (done = 0.0f; done < secs - 1e-4f; done += DT)
        n += ripples_step(r, &s_ps, &s_w, s, x, z, DT);
    return n;
}

static void how_many(void)
{
    Ripples r;
    int full, half;

    floor_world(seed_like(false));
    CHECK_EQ_INT(s_w.seed != 0, 1);
    particles_init(&s_ps);
    ripples_init(&r, 1);
    CHECK_EQ_INT(rain(&r, RIPPLE_RAIN - 0.01f, 0.0f, 0.0f, 10.0f), 0); /* no rain to speak of */
    CHECK_EQ_INT(particles_live(&s_ps), 0);
    full = rain(&r, 1.0f, 0.0f, 0.0f, 10.0f);
    CHECK_EQ_INT(full >= (int)(RIPPLE_RATE * 10.0f) - 2 && full <= (int)(RIPPLE_RATE * 10.0f) + 2, 1);
    ripples_init(&r, 1);
    half = rain(&r, 0.5f, 0.0f, 0.0f, 10.0f);
    CHECK_EQ_INT(half < full * 6 / 10 && half > full * 4 / 10, 1); /* fewer as it eases */
}

static void the_bits(void)
{
    Ripples r;
    int i, n = 0, bad = 0;

    floor_world(seed_like(false));
    particles_init(&s_ps);
    ripples_init(&r, 2);
    while (ripples_step(&r, &s_ps, &s_w, 1.0f, 3.0f, -2.0f, 0.01f) == 0)
        ;
    for (i = 0; i < PARTICLES_MAX; i++) {
        const Particle *p = &s_ps.p[i];

        if (p->life <= 0.0f)
            continue;
        n++;
        bad += !(fabsf(p->y - (FLOOR + 1 + PARTICLES_SIZE * 0.5f)) < 1e-4f); /* on the top */
        bad += !(fabsf(p->x - 3.0f) <= WEATHER_RADIUS + 1 && fabsf(p->z + 2.0f) <= WEATHER_RADIUS + 1);
        bad += !(p->vy > 0.0f);                                              /* a hop up */
        bad += !(fabsf(sqrtf(p->vx * p->vx + p->vz * p->vz) - RIPPLE_OUT) < 1e-3f); /* and out */
        bad += !(p->life <= RIPPLE_LIFE);
        bad += !(fabsf(p->t - light_vertex_t(0.0f, 1.0f)) < 1e-6f); /* lit as open sky */
    }
    CHECK_EQ_INT(n >= RIPPLE_BITS, 1);
    CHECK_EQ_INT(bad, 0);
    for (i = 0; i < 20; i++)
        particles_step(&s_ps, &s_w, DT);
    CHECK_EQ_INT(particles_live(&s_ps), 0); /* gone in RIPPLE_LIFE */
}

static void none(void)
{
    Ripples r;
    uint32_t dry = seed_like(true), snowy = seed_snowy();

    ripples_init(&r, 3);
    CHECK_EQ_INT(dry != 0 && snowy != 0, 1); /* both kinds found, so both run */
    floor_world(dry); /* a desert: no rain falls there */
    particles_init(&s_ps);
    CHECK_EQ_INT(rain(&r, 1.0f, 0.0f, 0.0f, 5.0f), 0);
    CHECK_EQ_INT(particles_live(&s_ps), 0);
    floor_world(snowy); /* snow: it settles, no splash */
    particles_init(&s_ps);
    CHECK_EQ_INT(rain(&r, 1.0f, 0.0f, 0.0f, 5.0f), 0);
    CHECK_EQ_INT(particles_live(&s_ps), 0);
    floor_world(seed_like(false)); /* far out of the loaded chunks */
    particles_init(&s_ps);
    CHECK_EQ_INT(rain(&r, 1.0f, 500.0f, 500.0f, 5.0f), 0);
    CHECK_EQ_INT(particles_live(&s_ps), 0);
}

void test_ripple(void)
{
    how_many();
    the_bits();
    none();
}
