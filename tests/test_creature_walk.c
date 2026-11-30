#include <math.h>
#include <stdio.h>
#include <string.h>

#include "block.h"
#include "creature.h"
#include "test.h"

/* Row 6-01b: animals wander (creature_walk.c): standing and walking by
 * turns, facing the way they walk, turning at their speed the short way,
 * never the same twice from different numbers, hopping up one block but
 * not two, stopping at drops, water and land not loaded, floating in water,
 * swimming slower and hopping out onto the shore, and slowing to a stop
 * when pushed, slower in the air. */

static World s_w;
static Creatures s_cs;

/* The cleared small world, block at y 10 under every loaded column. */
static void floor_world(int block)
{
    int x, z;

    test_world_cleared(&s_w);
    for (z = SMALL_MIN * CHUNK_SIZE; z < (SMALL_MIN + SMALL_CHUNKS) * CHUNK_SIZE; z++)
        for (x = SMALL_MIN * CHUNK_SIZE; x < (SMALL_MIN + SMALL_CHUNKS) * CHUNK_SIZE; x++)
            world_set(&s_w, x, 10, z, block);
}

static void fill(int x0, int y0, int z0, int x1, int y1, int z1, int block)
{
    int x, y, z;

    for (y = y0; y <= y1; y++)
        for (z = z0; z <= z1; z++)
            for (x = x0; x <= x1; x++)
                world_set(&s_w, x, y, z, block);
}

/* One pig standing at (x, y, z), its random numbers from rng. */
static Creature *pig_at(float x, float y, float z, uint32_t rng)
{
    Creature *c = &s_cs.c[0];

    creatures_init(&s_cs);
    c->live = true;
    c->kind = CREATURE_PIG;
    c->x = x;
    c->y = y;
    c->z = z;
    c->t = -1.0f;
    c->lit_age = CREATURE_LIGHT_REFRESH;
    c->rng = rng;
    return c;
}

/* A pig at (x, y, z) set walking along +x, not choosing again for a long time. */
static Creature *walker_at(float x, float y, float z)
{
    Creature *c = pig_at(x, y, z, 7u);

    c->walking = true;
    c->think = 1000.0f;
    return c;
}

static void step(void)
{
    creatures_think(&s_cs, &s_w, 1.0f / 30.0f);
    creatures_step(&s_cs, &s_w, 1.0f / 30.0f);
}

static void run(float seconds)
{
    int k, n = (int)(seconds * 30.0f + 0.5f);

    for (k = 0; k < n; k++)
        step();
}

static float angle_apart(float a, float b)
{
    float d = fmodf(fabsf(a - b), 6.2831853f);

    return d > 3.14159265f ? 6.2831853f - d : d;
}

/* On flat land for two minutes: it walks and stands by turns, goes
 * somewhere, stays on the ground, faces the way it walks, and changes its
 * way now and then. */
static void test_wander(void)
{
    Creature *c;
    int k, walking = 0, still = 0, wrong_way = 0, turns = 0, n = 120 * 30;
    float far = 0.0f, lo = 99.0f, hi = -99.0f, last_aim;

    floor_world(BLOCK_GRASS);
    c = pig_at(0.5f, 11.0f, 0.5f, 99u);
    last_aim = c->aim;
    for (k = 0; k < n; k++) {
        float speed, d;

        step();
        speed = sqrtf(c->vx * c->vx + c->vz * c->vz);
        d = sqrtf((c->x - 0.5f) * (c->x - 0.5f) + (c->z - 0.5f) * (c->z - 0.5f));
        far = d > far ? d : far;
        lo = c->y < lo ? c->y : lo;
        hi = c->y > hi ? c->y : hi;
        walking += speed > 0.5f * CREATURE_WALK_SPEED;
        still += speed < 0.05f;
        if (speed > 0.8f && angle_apart(atan2f(c->vz, c->vx), c->yaw) > 1.0f)
            wrong_way++;
        if (angle_apart(c->aim, last_aim) > 0.01f)
            turns++;
        last_aim = c->aim;
    }
    CHECK_EQ_INT(far > 3.0f, 1);
    CHECK_EQ_INT(walking > n / 6 && walking < n * 5 / 6, 1);
    CHECK_EQ_INT(still > n / 6, 1);
    CHECK_NEAR(lo, 11.0f, 1e-4);
    CHECK_NEAR(hi, 11.0f, 1e-4);
    CHECK_EQ_INT(wrong_way, 0);
    CHECK_EQ_INT(turns >= 4, 1);
    printf("     (pig wandering 120 s: %d%% walking, %d%% standing, %.1f blocks at most, %d new ways)\n",
           walking * 100 / n, still * 100 / n, far, turns);
}

/* The same numbers walk the same way; other numbers another way. */
static void test_same_numbers(void)
{
    Creature *c;
    float x0, z0;

    floor_world(BLOCK_GRASS);
    c = pig_at(0.5f, 11.0f, 0.5f, 12345u);
    run(30.0f);
    x0 = c->x;
    z0 = c->z;
    c = pig_at(0.5f, 11.0f, 0.5f, 12345u);
    run(30.0f);
    CHECK_NEAR(c->x, x0, 1e-6);
    CHECK_NEAR(c->z, z0, 1e-6);
    c = pig_at(0.5f, 11.0f, 0.5f, 54321u);
    run(30.0f);
    CHECK_EQ_INT(fabsf(c->x - x0) + fabsf(c->z - z0) > 0.5f, 1);
}

/* Up a one-block step onto a platform; never up a two-block wall. */
static void test_hop(void)
{
    Creature *c;
    int k;
    float most_x = -99.0f, most_y = -99.0f;

    floor_world(BLOCK_STONE);
    fill(3, 11, -3, 10, 11, 3, BLOCK_STONE);
    c = walker_at(0.5f, 11.0f, 0.5f);
    run(3.5f);
    CHECK_EQ_INT(c->x > 3.2f, 1);
    CHECK_NEAR(c->y, 12.0f, 1e-4);
    CHECK_NEAR(c->yaw, 0.0f, 1e-4); /* still facing +x */

    floor_world(BLOCK_STONE);
    fill(3, 11, -5, 3, 12, 5, BLOCK_STONE);
    c = walker_at(0.5f, 11.0f, 0.5f);
    for (k = 0; k < 5 * 30; k++) {
        step();
        most_x = c->x > most_x ? c->x : most_x;
        most_y = c->y > most_y ? c->y : most_y;
    }
    CHECK_EQ_INT(most_x + creature_half(CREATURE_PIG) <= 3.0f + 1e-4f, 1);
    CHECK_EQ_INT(most_y < 11.01f, 1); /* never hopped at it */
    CHECK_EQ_INT(angle_apart(c->aim, 0.0f) > 1.0f, 1); /* turned away */
}

/* It turns at CREATURE_TURN_SPEED, the short way round, and walks only
 * once it faces near its way. */
static void test_turns(void)
{
    Creature *c;
    int k;
    float most = 0.0f;

    floor_world(BLOCK_STONE);
    c = walker_at(0.5f, 11.0f, 0.5f);
    c->aim = 2.0f;
    for (k = 0; k < 5; k++) {
        float was = c->yaw, s;

        step();
        s = fabsf(c->vx) + fabsf(c->vz);
        most = s > most ? s : most;
        CHECK_NEAR(c->yaw - was, CREATURE_TURN_SPEED / 30.0f, 1e-4);
    }
    CHECK_NEAR(most, 0.0f, 1e-6); /* still 1.33 to turn: not walking yet */
    run(1.0f);
    CHECK_NEAR(c->yaw, 2.0f, 1e-4);
    CHECK_EQ_INT(sqrtf(c->vx * c->vx + c->vz * c->vz) > 0.9f * CREATURE_WALK_SPEED, 1);

    /* From 3.0 to -3.0 is 0.28 the short way, up through pi. */
    c = walker_at(0.5f, 11.0f, 0.5f);
    c->yaw = 3.0f;
    c->aim = -3.0f;
    step();
    CHECK_NEAR(c->yaw, 3.0f + CREATURE_TURN_SPEED / 30.0f, 1e-4);
}

/* Stops at the edge of a deep drop, but steps down one block. */
static void test_edges(void)
{
    Creature *c;
    int k;
    float most_x = -99.0f, lo_y = 99.0f;

    floor_world(BLOCK_STONE);
    fill(3, 10, -32, 31, 10, 31, BLOCK_AIR); /* nothing under there */
    c = walker_at(0.5f, 11.0f, 0.5f);
    for (k = 0; k < 6 * 30; k++) {
        step();
        most_x = c->x > most_x ? c->x : most_x;
        lo_y = c->y < lo_y ? c->y : lo_y;
    }
    CHECK_EQ_INT(most_x < 3.0f, 1);
    CHECK_NEAR(lo_y, 11.0f, 1e-4);

    /* Only CREATURE_DROP_MAX down, then ground: it goes. */
    fill(3, 10, -32, 31, 10, 31, BLOCK_AIR);
    fill(3, 10 - CREATURE_DROP_MAX, -32, 31, 10 - CREATURE_DROP_MAX, 31, BLOCK_STONE);
    c = walker_at(0.5f, 11.0f, 0.5f);
    run(4.0f);
    CHECK_EQ_INT(c->x > 3.5f, 1);
    CHECK_NEAR(c->y, 11.0f - (float)CREATURE_DROP_MAX, 1e-4);

    /* One more down is too far. */
    fill(3, 10 - CREATURE_DROP_MAX, -32, 31, 10 - CREATURE_DROP_MAX, 31, BLOCK_AIR);
    fill(3, 9 - CREATURE_DROP_MAX, -32, 31, 9 - CREATURE_DROP_MAX, 31, BLOCK_STONE);
    c = walker_at(0.5f, 11.0f, 0.5f);
    run(4.0f);
    CHECK_EQ_INT(c->x < 3.0f, 1);

    /* Water at the edge of the land: it stays on the land. */
    floor_world(BLOCK_STONE);
    fill(3, 10, -32, 31, 10, 31, BLOCK_WATER);
    fill(3, 9, -32, 31, 9, 31, BLOCK_STONE);
    c = walker_at(0.5f, 11.0f, 0.5f);
    run(4.0f);
    CHECK_EQ_INT(c->x < 3.0f, 1);

    /* Land not loaded: it stays on the loaded land. */
    floor_world(BLOCK_STONE);
    c = walker_at(29.5f, 11.0f, 0.5f);
    run(4.0f);
    CHECK_EQ_INT(c->x < (float)((SMALL_MIN + SMALL_CHUNKS) * CHUNK_SIZE), 1);
    CHECK_NEAR(c->y, 11.0f, 1e-4);
}

/* In deep water it floats up to the top and stays there; walking, it
 * hops out onto the shore. */
static void test_float(void)
{
    Creature *c;
    int k;
    float lo = 99.0f, hi = -99.0f;

    floor_world(BLOCK_STONE);
    fill(-3, 11, -3, 3, 15, 3, BLOCK_WATER); /* its top at 16 */
    c = pig_at(0.5f, 11.0f, 0.5f, 3u);
    c->think = 1000.0f; /* stands */
    run(6.0f);
    for (k = 0; k < 3 * 30; k++) {
        step();
        lo = c->y < lo ? c->y : lo;
        hi = c->y > hi ? c->y : hi;
    }
    CHECK_EQ_INT(lo > 15.0f && hi < 16.2f, 1);
    CHECK_EQ_INT(fabsf(c->x - 0.5f) + fabsf(c->z - 0.5f) < 0.01f, 1);

    /* Falling in from high up, it slows at once, never near the bottom. */
    floor_world(BLOCK_STONE);
    fill(-3, 11, -3, 3, 15, 3, BLOCK_WATER);
    c = pig_at(0.5f, 25.0f, 0.5f, 3u);
    c->think = 1000.0f;
    lo = 99.0f;
    for (k = 0; k < 4 * 30; k++) {
        step();
        lo = c->y < lo ? c->y : lo;
    }
    CHECK_EQ_INT(lo > 13.5f, 1);
    CHECK_EQ_INT(c->y > 15.0f && c->y < 16.2f, 1);

    /* Swimming, slower than it walks, to a shore as high as the water's
     * top: out onto it, bobbing at the top on the way. */
    floor_world(BLOCK_STONE);
    fill(-6, 11, -3, 2, 15, 3, BLOCK_WATER);
    fill(3, 11, -3, 12, 15, 3, BLOCK_STONE);
    c = walker_at(0.5f, 15.5f, 0.5f);
    hi = 0.0f;
    for (k = 0; k < 6 * 30; k++) {
        step();
        if (c->x < 2.0f) {
            float s = sqrtf(c->vx * c->vx + c->vz * c->vz);

            hi = s > hi ? s : hi;
        }
    }
    CHECK_EQ_INT(hi > 0.9f * CREATURE_SWIM_SPEED && hi < CREATURE_SWIM_SPEED + 1e-3f, 1);
    CHECK_EQ_INT(c->x > 3.5f, 1);
    CHECK_NEAR(c->y, 16.0f, 1e-4);
}

/* Pushed while standing, it slows to a stop on its own; in a chunk not
 * loaded it neither chooses nor turns. */
static void test_slows_and_waits(void)
{
    Creature *c;

    floor_world(BLOCK_STONE);
    c = pig_at(0.5f, 11.0f, 0.5f, 5u);
    c->think = 1000.0f;
    c->vx = 5.0f;
    run(1.0f);
    CHECK_EQ_INT(fabsf(c->vx) < 0.05f, 1);
    CHECK_EQ_INT(c->x > 0.6f && c->x < 1.5f, 1);

    /* In the air it keeps more of a push than on the ground. */
    c = pig_at(0.5f, 14.0f, 0.5f, 5u);
    c->think = 1000.0f;
    c->vx = 3.0f;
    run(0.1f);
    CHECK_EQ_INT(c->y > 11.5f && c->vx > 1.5f, 1);

    c = pig_at(200.5f, 50.0f, 200.5f, 5u);
    c->think = 1.0f;
    c->yaw = 1.0f;
    c->aim = -1.0f;
    c->walking = true;
    run(2.0f);
    CHECK_NEAR(c->think, 1.0f, 1e-6);
    CHECK_NEAR(c->yaw, 1.0f, 1e-6);
    CHECK_EQ_INT(c->rng, 5u);
}

void test_creature_walk(void)
{
    test_wander();
    test_same_numbers();
    test_hop();
    test_turns();
    test_edges();
    test_float();
    test_slows_and_waits();
}
