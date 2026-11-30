#include <math.h>

#include "block.h"
#include "rail.h"
#include "test.h"
#include "vehicle.h"
#include "world.h"

/* Row 6-06b: how minecarts move (boats: test_vehicle.c). A cart runs
 * along straight track, round corners, up and down slopes, stops at the
 * end, runs back when pulled, leaves the track when its rail goes and gets
 * back on when it lands on one. */

#define L 64 /* stone at L - 1, things stand at L */
#define EAST 1.5707963f /* camera.h: yaw 0 looks along -z, a quarter turn along +x */
#define DT (1.0f / 30.0f)

static World s_w;
static Vehicles s_vs;

static void ground(void)
{
    int x, z;

    test_world_cleared(&s_w);
    for (z = -24; z <= 24; z++)
        for (x = -24; x <= 24; x++)
            world_set(&s_w, x, L - 1, z, BLOCK_STONE);
}

static void run(Vehicle *v, float push, float turn, float secs)
{
    int n = (int)(secs / DT + 0.5f);

    while (n-- > 0)
        vehicle_step(v, &s_w, push, turn, DT);
}

/* The pad held toward world yaw `way` (as ride_controls() turns it into
 * a push along the way the cart faces, which flips when it runs back). */
static void pull(Vehicle *v, float way, float secs)
{
    int n = (int)(secs / DT + 0.5f);

    while (n-- > 0)
        vehicle_step(v, &s_w, cosf(way - v->yaw), 0.0f, DT);
}

/* Track along x from -8 to 8 at L. */
static void straight(void)
{
    int x;

    ground();
    for (x = -8; x <= 8; x++)
        world_set(&s_w, x, L, 0, BLOCK_RAIL + RAIL_X);
}

static void test_cart_straight(void)
{
    Vehicle *v;
    float x0;

    straight();
    vehicles_init(&s_vs);
    v = &s_vs.v[vehicle_add(&s_vs, &s_w, VEHICLE_CART, 0.5f, L, 0.5f, EAST + 0.3f)];
    CHECK_EQ_INT(v->on_rail, 1);
    CHECK_EQ_INT(v->rx == 0 && v->ry == L && v->rz == 0, 1);
    CHECK_EQ_INT(v->from == FACE_NEG_X && v->to == FACE_POS_X, 1); /* the end nearer the way it faced */
    CHECK_NEAR(v->yaw, EAST, 1e-4f);
    CHECK_NEAR(v->speed, 0.0f, 1e-6f);
    /* Nobody pushing on a level track: it stays put. */
    run(v, 0.0f, 0.0f, 1.0f);
    CHECK_NEAR(v->x, 0.5f, 1e-4f);
    /* Pushed, it runs along +x, on the track's line. */
    run(v, 1.0f, 0.0f, 1.0f);
    CHECK_EQ_INT(v->x > 1.9f, 1);
    CHECK_NEAR(v->z, 0.5f, 1e-4f);
    CHECK_NEAR(v->y, (float)L, 1e-4f);
    CHECK_NEAR(v->speed, VEHICLE_CART_PUSH - VEHICLE_CART_FRICTION, 0.05f);
    /* Let go, friction slows it, a little. */
    x0 = v->x;
    run(v, 0.0f, 0.0f, 1.0f);
    CHECK_EQ_INT(v->x > x0 + 3.0f, 1);
    CHECK_NEAR(v->speed, VEHICLE_CART_PUSH - 2.0f * VEHICLE_CART_FRICTION, 0.05f);
    /* It stops at the end of the track, x 9, and stays. */
    run(v, 1.0f, 0.0f, 5.0f);
    CHECK_NEAR(v->x, 9.0f, 1e-4f);
    CHECK_EQ_INT(v->rx, 8);
    CHECK_NEAR(v->speed, 0.0f, 1e-6f);
    CHECK_EQ_INT(v->on_rail, 1);
    /* Pulled back it runs the other way, now facing -x. */
    pull(v, -EAST, 1.0f);
    CHECK_EQ_INT(v->x < 8.0f, 1);
    CHECK_EQ_INT(v->to, FACE_NEG_X);
    CHECK_NEAR(v->yaw, -EAST, 1e-4f);
    /* Never faster than its top speed. */
    run(v, 1.0f, 0.0f, 3.0f);
    CHECK_EQ_INT(v->speed <= VEHICLE_CART_SPEED + 1e-4f, 1);
    CHECK_EQ_INT(v->x >= -8.0f, 1);
}

/* Round a corner: along +x, then the corner rail at x 4 turns it onto
 * track along +z. */
static void test_cart_corner(void)
{
    Vehicle *v;
    int x, z;

    ground();
    for (x = 0; x < 4; x++)
        world_set(&s_w, x, L, 0, BLOCK_RAIL + RAIL_X);
    world_set(&s_w, 4, L, 0, BLOCK_RAIL + RAIL_NX_PZ);
    for (z = 1; z <= 6; z++)
        world_set(&s_w, 4, L, z, BLOCK_RAIL + RAIL_Z);
    vehicles_init(&s_vs);
    v = &s_vs.v[vehicle_add(&s_vs, &s_w, VEHICLE_CART, 0.5f, L, 0.5f, EAST)];
    v->speed = 4.0f;
    run(v, 0.0f, 0.0f, 4.0f);
    CHECK_NEAR(v->x, 4.5f, 1e-4f);
    CHECK_NEAR(v->z, 7.0f, 1e-4f); /* the track's end */
    CHECK_EQ_INT(v->rx == 4 && v->rz == 6, 1);
    CHECK_NEAR(v->yaw, 3.1415927f, 1e-3f); /* facing +z */
    /* And back round it. */
    pull(v, 0.0f, 0.2f);
    v->speed = 4.0f;
    run(v, 0.0f, 0.0f, 4.0f);
    CHECK_NEAR(v->x, 0.0f, 1e-4f);
    CHECK_NEAR(v->z, 0.5f, 1e-4f);
}

/* Track along x at L up to x 2, a slope at x 3 rising to +x, and on at
 * L + 1 (on stone) from x 4 to 8. */
static void hill(void)
{
    int x;

    ground();
    for (x = -8; x <= 2; x++)
        world_set(&s_w, x, L, 0, BLOCK_RAIL + RAIL_X);
    world_set(&s_w, 3, L, 0, BLOCK_RAIL + RAIL_UP_PX);
    for (x = 4; x <= 8; x++) {
        world_set(&s_w, x, L, 0, BLOCK_STONE);
        world_set(&s_w, x, L + 1, 0, BLOCK_RAIL + RAIL_X);
    }
}

static void test_cart_slope(void)
{
    Vehicle *v;
    float top = 0.0f;
    int n;

    hill();
    vehicles_init(&s_vs);
    /* Left on the slope, it rolls down it, toward -x. */
    v = &s_vs.v[vehicle_add(&s_vs, &s_w, VEHICLE_CART, 3.5f, L + 0.5f, 0.5f, EAST)];
    CHECK_EQ_INT(v->on_rail && v->rx == 3 && v->ry == L, 1);
    CHECK_NEAR(v->y, L + 0.5f, 1e-4f); /* halfway up */
    run(v, 0.0f, 0.0f, 0.8f);
    CHECK_EQ_INT(v->x < 3.0f, 1);
    CHECK_EQ_INT(v->to, FACE_NEG_X);
    CHECK_EQ_INT(v->speed > 1.0f, 1);
    CHECK_NEAR(v->y, (float)L, 1e-4f);
    /* Fast, it climbs it, and runs on along the top. */
    vehicles_init(&s_vs);
    v = &s_vs.v[vehicle_add(&s_vs, &s_w, VEHICLE_CART, -5.5f, L, 0.5f, EAST)];
    v->speed = VEHICLE_CART_SPEED;
    run(v, 0.0f, 0.0f, 1.5f);
    CHECK_EQ_INT(v->x > 4.0f, 1);
    CHECK_NEAR(v->y, (float)(L + 1), 1e-4f);
    CHECK_EQ_INT(v->ry, L + 1);
    /* Slow, it gets partway up and rolls back down. */
    vehicles_init(&s_vs);
    v = &s_vs.v[vehicle_add(&s_vs, &s_w, VEHICLE_CART, 0.5f, L, 0.5f, EAST)];
    v->speed = 3.0f;
    for (n = 0; n < 90; n++) {
        vehicle_step(v, &s_w, 0.0f, 0.0f, DT);
        if (v->y > top)
            top = v->y;
    }
    CHECK_EQ_INT(top > L + 0.05f && top < L + 1.0f, 1);
    CHECK_EQ_INT(v->to, FACE_NEG_X);
    CHECK_NEAR(v->y, (float)L, 1e-4f);
    /* Coming down off the top it runs onto the slope and down it. */
    vehicles_init(&s_vs);
    v = &s_vs.v[vehicle_add(&s_vs, &s_w, VEHICLE_CART, 6.5f, L + 1.0f, 0.5f, -EAST)];
    v->speed = 3.0f;
    run(v, 0.0f, 0.0f, 2.0f);
    CHECK_EQ_INT(v->x < 2.0f, 1);
    CHECK_NEAR(v->y, (float)L, 1e-4f);
}

/* Its rail broken under it, it leaves the track and slides to a stop;
 * dropped onto a rail, it gets on the track. */
static void test_cart_off(void)
{
    Vehicle *v;
    float x;

    straight();
    vehicles_init(&s_vs);
    v = &s_vs.v[vehicle_add(&s_vs, &s_w, VEHICLE_CART, 0.5f, L, 0.5f, EAST)];
    v->speed = 2.0f;
    run(v, 0.0f, 0.0f, 0.1f);
    world_set(&s_w, v->rx, L, 0, BLOCK_AIR);
    world_set(&s_w, v->rx + 1, L, 0, BLOCK_AIR);
    world_set(&s_w, v->rx + 2, L, 0, BLOCK_AIR);
    vehicle_step(v, &s_w, 0.0f, 0.0f, DT);
    CHECK_EQ_INT(v->on_rail, 0);
    CHECK_NEAR(v->vx, 2.0f, 0.06f);
    x = v->x;
    run(v, 0.0f, 0.0f, 0.3f);
    CHECK_EQ_INT(v->x > x, 1);
    v->x = -6.5f; /* well clear of the rails, then let it stop */
    v->z = 5.5f;
    v->vx = 2.0f;
    run(v, 0.0f, 0.0f, 2.0f);
    CHECK_NEAR(v->vx, 0.0f, 1e-4f);
    CHECK_NEAR(v->y, (float)L, 1e-4f);
    CHECK_EQ_INT(v->on_rail, 0);
    /* Dropped from above onto the rail at x 6. */
    v->x = 6.5f;
    v->y = L + 3.0f;
    v->z = 0.5f;
    v->vx = v->vy = v->vz = 0.0f;
    run(v, 0.0f, 0.0f, 1.0f);
    CHECK_EQ_INT(v->on_rail, 1);
    CHECK_EQ_INT(v->rx == 6 && v->ry == L, 1);
    CHECK_NEAR(v->y, (float)L, 1e-4f);
    /* A rail laid beside reshapes the one under it into a corner: it
     * follows the new shape. */
    world_set(&s_w, 6, L, 0, BLOCK_RAIL + RAIL_NX_PZ);
    world_set(&s_w, 6, L, 1, BLOCK_RAIL + RAIL_Z);
    v->yaw = 0.0f;
    v->speed = 1.0f;
    vehicle_step(v, &s_w, 0.0f, 0.0f, DT);
    CHECK_EQ_INT(v->on_rail, 1);
    CHECK_EQ_INT((v->from == FACE_NEG_X && v->to == FACE_POS_Z) || (v->from == FACE_POS_Z && v->to == FACE_NEG_X), 1);
    CHECK_NEAR(v->speed, 1.0f, 0.05f);
}

/* All of them move, the ridden one is left to vehicle_step(); hits wear
 * off after a while. */

void test_cart(void)
{
    test_cart_straight();
    test_cart_corner();
    test_cart_slope();
    test_cart_off();
}
