#include <math.h>

#include "block.h"
#include "rail.h"
#include "test.h"
#include "vehicle.h"
#include "world.h"

/* Row 6-06b: how boats and minecarts move. A boat floats on the water
 * line, goes where it points, creeps on land and falls in the air; a cart
 * runs along straight track, round corners, up and down slopes, stops at
 * the end, runs back when pulled, leaves the track when its rail goes and
 * gets back on when it lands on one. */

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

/* A pool three deep over x, z -20 to 20, on the stone. */
static void pool(void)
{
    int x, y, z;

    ground();
    for (y = L; y < L + 3; y++)
        for (z = -20; z <= 20; z++)
            for (x = -20; x <= 20; x++)
                world_set(&s_w, x, y, z, BLOCK_WATER);
}

static void run(Vehicle *v, float push, float turn, float secs)
{
    int n = (int)(secs / DT + 0.5f);

    while (n-- > 0)
        vehicle_step(v, &s_w, push, turn, DT);
}

static float flat_speed(const Vehicle *v)
{
    return sqrtf(v->vx * v->vx + v->vz * v->vz);
}

static void test_vehicle_slots(void)
{
    int i;

    ground();
    vehicles_init(&s_vs);
    CHECK_EQ_INT(vehicles_live(&s_vs), 0);
    CHECK_EQ_INT(vehicle_add(&s_vs, &s_w, VEHICLE_NONE, 0.5f, L, 0.5f, 0.0f), -1);
    CHECK_EQ_INT(vehicle_add(&s_vs, &s_w, 7, 0.5f, L, 0.5f, 0.0f), -1);
    for (i = 0; i < VEHICLE_MAX; i++)
        CHECK_EQ_INT(vehicle_add(&s_vs, &s_w, i & 1 ? VEHICLE_CART : VEHICLE_BOAT, 0.5f, L, 0.5f, 0.0f), i);
    CHECK_EQ_INT(vehicle_add(&s_vs, &s_w, VEHICLE_BOAT, 0.5f, L, 0.5f, 0.0f), -1); /* full */
    CHECK_EQ_INT(vehicles_live(&s_vs), VEHICLE_MAX);
    vehicle_remove(&s_vs, 5);
    CHECK_EQ_INT(vehicles_live(&s_vs), VEHICLE_MAX - 1);
    CHECK_EQ_INT(s_vs.v[5].kind, VEHICLE_NONE);
    CHECK_EQ_INT(vehicle_add(&s_vs, &s_w, VEHICLE_BOAT, 0.5f, L, 0.5f, 0.0f), 5); /* the freed slot */
    vehicle_remove(&s_vs, -1); /* nothing */
    vehicle_remove(&s_vs, VEHICLE_MAX);
    CHECK_EQ_INT(vehicles_live(&s_vs), VEHICLE_MAX);
    CHECK_EQ_INT(vehicle_half(VEHICLE_BOAT) > vehicle_half(VEHICLE_CART), 1);
    CHECK_EQ_INT(vehicle_high(VEHICLE_CART) > vehicle_high(VEHICLE_BOAT), 1);

    /* Put down facing as the camera (0 to a whole turn): kept within a
     * half turn either way, as the file keeps it (save_vehicles.h). */
    vehicles_init(&s_vs);
    i = vehicle_add(&s_vs, &s_w, VEHICLE_CART, 0.5f, L, 0.5f, 5.0f);
    CHECK_NEAR(s_vs.v[i].yaw, 5.0f - 6.2831853f, 1e-5);
    i = vehicle_add(&s_vs, &s_w, VEHICLE_BOAT, 0.5f, L, 0.5f, -4.0f);
    CHECK_NEAR(s_vs.v[i].yaw, -4.0f + 6.2831853f, 1e-5);
    i = vehicle_add(&s_vs, &s_w, VEHICLE_BOAT, 0.5f, L, 0.5f, NAN);
    CHECK_NEAR(s_vs.v[i].yaw, 0.0f, 1e-7);
}

/* Dropped over water it comes down and floats with its bottom
 * VEHICLE_BOAT_DRAFT under the water line, still. */
static void test_boat_float(void)
{
    Vehicle *v;
    float surface;

    pool();
    vehicles_init(&s_vs);
    v = &s_vs.v[vehicle_add(&s_vs, &s_w, VEHICLE_BOAT, 0.5f, L + 4.0f, 0.5f, 0.0f)];
    CHECK_EQ_INT(vehicle_in_water(&s_w, v, NULL), 0);
    run(v, 0.0f, 0.0f, 4.0f);
    CHECK_EQ_INT(vehicle_in_water(&s_w, v, &surface), 1);
    CHECK_NEAR(surface, (float)(L + 3) - 0.2f, 0.25f); /* the top of the pool, about */
    CHECK_NEAR(v->y, surface - VEHICLE_BOAT_DRAFT, 0.02f);
    CHECK_NEAR(v->vy, 0.0f, 0.05f);
    CHECK_NEAR(v->x, 0.5f, 1e-4f);
    CHECK_NEAR(v->z, 0.5f, 1e-4f);
}

/* Pushed, it goes the way it points (yaw 0: -z; a quarter turn: +x), up
 * to its top speed; turning turns it; let go, the water slows it. */
static void test_boat_drive(void)
{
    Vehicle *v;
    float s;

    pool();
    vehicles_init(&s_vs);
    v = &s_vs.v[vehicle_add(&s_vs, &s_w, VEHICLE_BOAT, 0.5f, L + 2.5f, 0.5f, 0.0f)];
    run(v, 0.0f, 0.0f, 2.0f); /* settle */
    run(v, 1.0f, 0.0f, 1.0f);
    CHECK_EQ_INT(v->z < -1.0f, 1);
    CHECK_NEAR(v->x, 0.5f, 1e-3f);
    CHECK_EQ_INT(v->vz < 0.0f, 1);
    run(v, 1.0f, 0.0f, 2.0f);
    s = flat_speed(v);
    CHECK_EQ_INT(s > 3.0f && s <= VEHICLE_BOAT_SPEED + 1e-3f, 1);
    /* Let go: the water takes its speed. */
    run(v, 0.0f, 0.0f, 3.0f);
    CHECK_EQ_INT(flat_speed(v) < s * 0.1f, 1);
    /* Turned a quarter, it goes along +x. */
    v->x = 0.5f;
    v->z = 0.5f;
    v->vx = v->vz = 0.0f;
    run(v, 0.0f, 1.0f, EAST / VEHICLE_BOAT_TURN);
    CHECK_NEAR(v->yaw, EAST, 0.08f);
    v->yaw = EAST;
    run(v, 1.0f, 0.0f, 1.5f);
    CHECK_EQ_INT(v->x > 2.0f, 1);
    CHECK_NEAR(v->z, 0.5f, 1e-3f);
    /* Turning left goes the other way round. */
    run(v, 0.0f, -1.0f, 0.5f);
    CHECK_EQ_INT(v->yaw < EAST, 1);
    /* Pulled back it backs up, slower than it goes forward. */
    v->x = 0.5f;
    v->z = 0.5f;
    v->vx = v->vz = 0.0f;
    v->yaw = 0.0f;
    run(v, -1.0f, 0.0f, 4.0f);
    CHECK_EQ_INT(v->z > 1.5f, 1);
    CHECK_EQ_INT(flat_speed(v) <= VEHICLE_BOAT_SPEED * 0.5f + 1e-3f, 1);
    /* Sideways speed slips away fast: it goes where it points. */
    v->vx = 4.0f;
    v->vz = 0.0f;
    v->yaw = 0.0f;
    run(v, 0.0f, 0.0f, 1.0f);
    CHECK_EQ_INT(fabsf(v->vx) < 0.1f, 1);
}

/* On land it only creeps; in the air it falls and lands on top of what
 * is under it; it never goes into a wall. */
static void test_boat_land(void)
{
    Vehicle *v;
    int y;

    ground();
    vehicles_init(&s_vs);
    v = &s_vs.v[vehicle_add(&s_vs, &s_w, VEHICLE_BOAT, 0.5f, L + 5.0f, 0.5f, 0.0f)];
    run(v, 0.0f, 0.0f, 2.0f);
    CHECK_NEAR(v->y, (float)L, 1e-4f);
    run(v, 1.0f, 0.0f, 3.0f);
    CHECK_EQ_INT(flat_speed(v) <= VEHICLE_BOAT_LAND + 1e-3f, 1);
    CHECK_EQ_INT(v->z < 0.0f && v->z > 0.5f - 3.0f * VEHICLE_BOAT_LAND - 0.01f, 1);
    CHECK_NEAR(v->y, (float)L, 1e-4f);
    /* A wall at z = -5, in the pool: it stops flush against it. */
    pool();
    for (y = L; y < L + 4; y++)
        world_set(&s_w, 0, y, -5, BLOCK_STONE);
    v->x = 0.5f;
    v->y = L + 2.5f;
    v->z = 0.5f;
    v->vx = v->vy = v->vz = 0.0f;
    v->yaw = 0.0f;
    run(v, 1.0f, 0.0f, 5.0f);
    CHECK_NEAR(v->z, -4.0f + VEHICLE_BOAT_HALF, 0.02f);
    CHECK_NEAR(v->vz, 0.0f, 1e-4f);
}

static void test_vehicles_step(void)
{
    int a, b;

    pool();
    vehicles_init(&s_vs);
    a = vehicle_add(&s_vs, &s_w, VEHICLE_BOAT, 0.5f, L + 5.0f, 0.5f, 0.0f);
    b = vehicle_add(&s_vs, &s_w, VEHICLE_BOAT, 4.5f, L + 5.0f, 0.5f, 0.0f);
    s_vs.v[a].hits = 2;
    s_vs.v[a].since_hit = 0.0f;
    vehicles_step(&s_vs, &s_w, b, 0.5f);
    CHECK_EQ_INT(s_vs.v[a].y < L + 5.0f, 1);
    CHECK_NEAR(s_vs.v[b].y, L + 5.0f, 1e-6f);
    CHECK_EQ_INT(s_vs.v[a].hits, 2);
    vehicles_step(&s_vs, &s_w, -1, 1.0f);
    vehicles_step(&s_vs, &s_w, -1, 1.0f);
    CHECK_EQ_INT(s_vs.v[a].hits, 0);
    CHECK_EQ_INT(s_vs.v[b].y < L + 5.0f, 1);
}

static void test_vehicle_ray(void)
{
    float d = 0.0f;
    int a;

    ground();
    vehicles_init(&s_vs);
    a = vehicle_add(&s_vs, &s_w, VEHICLE_BOAT, 0.5f, L, -2.5f, 0.0f);
    vehicle_add(&s_vs, &s_w, VEHICLE_BOAT, 0.5f, L, -6.5f, 0.0f); /* behind it */
    CHECK_EQ_INT(vehicle_ray(&s_vs, 0.5f, L + 0.3f, 0.5f, 0.0f, 0.0f, -1.0f, 5.0f, &d), a);
    CHECK_NEAR(d, 3.0f - VEHICLE_BOAT_HALF, 1e-4f);
    CHECK_EQ_INT(vehicle_ray(&s_vs, 0.5f, L + 0.3f, 0.5f, 0.0f, 0.0f, 1.0f, 5.0f, &d), -1);  /* the other way */
    CHECK_EQ_INT(vehicle_ray(&s_vs, 0.5f, L + 0.3f, 0.5f, 0.0f, 0.0f, -1.0f, 2.0f, &d), -1); /* out of reach */
    CHECK_EQ_INT(vehicle_ray(&s_vs, 0.5f, L + 1.0f, 0.5f, 0.0f, 0.0f, -1.0f, 5.0f, &d), -1); /* over it */
    vehicle_remove(&s_vs, a);
    CHECK_EQ_INT(vehicle_ray(&s_vs, 0.5f, L + 0.3f, 0.5f, 0.0f, 0.0f, -1.0f, 9.0f, &d), a + 1);
}

void test_vehicle(void)
{
    test_vehicle_slots();
    test_boat_float();
    test_boat_drive();
    test_boat_land();
    test_vehicles_step();
    test_vehicle_ray();
}
