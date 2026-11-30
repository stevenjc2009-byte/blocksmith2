#include <math.h>

#include "block.h"
#include "item.h"
#include "rail.h"
#include "ride.h"
#include "test.h"
#include "world.h"

/* Row 6-06c: putting boats and minecarts down, getting in and out, hitting
 * and breaking them, and what the circle pad does while riding
 * (ride.h). */

#define L 64 /* stone at L - 1, things stand at L */
#define EAST 1.5707963f /* camera.h: yaw 0 looks along -z, a quarter turn along +x */
#define GAP (VEHICLE_BOAT_HALF + PLAYER_HALF + 0.05f) /* where the rider gets out */

static World s_w;
static Rides s_r;
static Player s_p;

static void ground(void)
{
    int x, z;

    test_world_cleared(&s_w);
    for (z = -24; z <= 24; z++)
        for (x = -24; x <= 24; x++)
            world_set(&s_w, x, L - 1, z, BLOCK_STONE);
    rides_init(&s_r);
    s_p.x = s_p.y = s_p.z = s_p.vy = 0.0f;
    s_p.on_ground = false;
}

/* A pool three deep over x, z -20 to 20, on the stone: its top at L + 3. */
static void pool(void)
{
    int x, y, z;

    ground();
    for (y = L; y < L + 3; y++)
        for (z = -20; z <= 20; z++)
            for (x = -20; x <= 20; x++)
                world_set(&s_w, x, y, z, BLOCK_WATER);
}

static RayHit hit_at(int x, int y, int z, int face, float dist)
{
    RayHit h;

    h.x = x;
    h.y = y;
    h.z = z;
    h.face = face;
    h.dist = dist;
    return h;
}

/* Put a boat looking straight down from (0.5, from, 0.5). */
static int boat_down(float from, const RayHit *hit)
{
    return ride_place(&s_r, &s_w, ITEM_BOAT, 0.5f, from, 0.5f, 0.0f, -1.0f, 0.0f, 0.3f, hit);
}

static void test_ride_kinds(void)
{
    CHECK_EQ_INT(ride_kind(ITEM_BOAT), VEHICLE_BOAT);
    CHECK_EQ_INT(ride_kind(ITEM_MINECART), VEHICLE_CART);
    CHECK_EQ_INT(ride_kind(BLOCK_STONE), VEHICLE_NONE);
    CHECK_EQ_INT(ride_item(VEHICLE_BOAT), ITEM_BOAT);
    CHECK_EQ_INT(ride_item(VEHICLE_CART), ITEM_MINECART);
    CHECK_EQ_INT(ride_item(VEHICLE_NONE), 0);
}

/* A boat goes on the first water looked at, floating, facing the camera's
 * way; not where it would stick in a bank; on a block nearer than the
 * water instead. */
static void test_ride_place_water(void)
{
    RayHit top;
    int i;

    pool();
    i = boat_down(L + 4.5f, NULL);
    CHECK_EQ_INT(i, 0);
    CHECK_EQ_INT(s_r.vs.v[0].kind, VEHICLE_BOAT);
    CHECK_NEAR(s_r.vs.v[0].x, 0.5f, 1e-6f);
    CHECK_NEAR(s_r.vs.v[0].z, 0.5f, 1e-6f);
    CHECK_NEAR(s_r.vs.v[0].y, L + 3.0f - VEHICLE_BOAT_DRAFT, 1e-4f);
    CHECK_NEAR(s_r.vs.v[0].yaw, 0.3f, 1e-6f);

    /* Water out of reach: nothing (no block was hit either). */
    pool();
    CHECK_EQ_INT(boat_down(L + 9.0f, NULL), -1);
    CHECK_EQ_INT(vehicles_live(&s_r.vs), 0);

    /* A bank beside the cell looked at, at the water line: no room. */
    pool();
    world_set(&s_w, 1, L + 2, 0, BLOCK_STONE);
    CHECK_EQ_INT(boat_down(L + 4.5f, NULL), -1);
    CHECK_EQ_INT(vehicles_live(&s_r.vs), 0);

    /* A block over the water, looked at first: the boat goes on top of it. */
    pool();
    world_set(&s_w, 0, L + 3, 0, BLOCK_STONE);
    top = hit_at(0, L + 3, 0, FACE_POS_Y, 0.5f);
    CHECK_EQ_INT(boat_down(L + 4.5f, &top), 0);
    CHECK_NEAR(s_r.vs.v[0].y, L + 4.0f, 1e-6f);
}

/* On land a boat goes on top of the block looked at, or in a see-through
 * cell (a torch's) on what is under it; never against a side. */
static void test_ride_place_land(void)
{
    RayHit h;

    ground();
    h = hit_at(3, L - 1, 0, FACE_POS_Y, 2.0f);
    CHECK_EQ_INT(boat_down(L + 1.62f, &h), 0);
    CHECK_NEAR(s_r.vs.v[0].x, 3.5f, 1e-6f);
    CHECK_NEAR(s_r.vs.v[0].y, (float)L, 1e-6f);

    ground();
    world_set(&s_w, 3, L, 0, BLOCK_TORCH);
    h = hit_at(3, L, 0, FACE_POS_Y, 2.0f);
    CHECK_EQ_INT(boat_down(L + 1.62f, &h), 0);
    CHECK_NEAR(s_r.vs.v[0].y, (float)L, 1e-6f);

    ground();
    h = hit_at(3, L - 1, 0, FACE_POS_X, 2.0f);
    CHECK_EQ_INT(boat_down(L + 1.62f, &h), -1);
    CHECK_EQ_INT(boat_down(L + 1.62f, NULL), -1);
    CHECK_EQ_INT(vehicles_live(&s_r.vs), 0);

    /* Under a low roof it fits; with a block where its side goes, not. */
    ground();
    world_set(&s_w, 3, L, 0, BLOCK_TORCH);
    world_set(&s_w, 3, L + 1, 0, BLOCK_STONE); /* boat top L + 0.6: fits */
    h = hit_at(3, L, 0, FACE_POS_Y, 1.0f);
    CHECK_EQ_INT(boat_down(L + 1.62f, &h), 0);
    world_set(&s_w, 4, L, 0, BLOCK_STONE); /* its side would be in this */
    rides_init(&s_r);
    CHECK_EQ_INT(boat_down(L + 1.62f, &h), -1);
}

/* A minecart goes only on a rail, on the track. All VEHICLE_MAX used:
 * nothing more goes down. */
static void test_ride_place_cart(void)
{
    RayHit h;
    int x, i;

    ground();
    for (x = 0; x <= 3; x++)
        world_set(&s_w, x, L, 0, BLOCK_RAIL + RAIL_X);
    h = hit_at(1, L, 0, FACE_POS_Y, 2.0f);
    i = ride_place(&s_r, &s_w, ITEM_MINECART, 1.5f, L + 1.62f, 2.0f, 0.0f, -0.6f, -0.8f, EAST, &h);
    CHECK_EQ_INT(i, 0);
    CHECK_EQ_INT(s_r.vs.v[0].kind, VEHICLE_CART);
    CHECK_EQ_INT(s_r.vs.v[0].on_rail, 1);
    CHECK_NEAR(s_r.vs.v[0].x, 1.5f, 1e-4f);
    CHECK_NEAR(s_r.vs.v[0].z, 0.5f, 1e-4f);
    h = hit_at(1, L - 1, 2, FACE_POS_Y, 2.0f); /* stone */
    CHECK_EQ_INT(ride_place(&s_r, &s_w, ITEM_MINECART, 1.5f, L + 1.62f, 3.0f, 0.0f, -1.0f, 0.0f, 0.0f, &h), -1);
    CHECK_EQ_INT(ride_place(&s_r, &s_w, ITEM_MINECART, 1.5f, L + 1.62f, 3.0f, 0.0f, -1.0f, 0.0f, 0.0f, NULL), -1);
    h = hit_at(1, L, 0, FACE_POS_Y, 2.0f);
    CHECK_EQ_INT(ride_place(&s_r, &s_w, BLOCK_STONE, 1.5f, L + 1.62f, 2.0f, 0.0f, -1.0f, 0.0f, 0.0f, &h), -1);
    CHECK_EQ_INT(vehicles_live(&s_r.vs), 1);

    for (i = 1; i < VEHICLE_MAX; i++)
        vehicle_add(&s_r.vs, &s_w, VEHICLE_BOAT, (float)i, (float)L, 9.5f, 0.0f);
    CHECK_EQ_INT(vehicles_live(&s_r.vs), VEHICLE_MAX);
    CHECK_EQ_INT(ride_place(&s_r, &s_w, ITEM_MINECART, 1.5f, L + 1.62f, 2.0f, 0.0f, -1.0f, 0.0f, 0.0f, &h), -1);
}

/* In: sat in it, feet under the seat, standing; not in two at once. */
static void test_ride_get_on(void)
{
    int a, b;

    ground();
    a = vehicle_add(&s_r.vs, &s_w, VEHICLE_BOAT, 0.5f, L, 0.5f, 0.0f);
    b = vehicle_add(&s_r.vs, &s_w, VEHICLE_CART, 5.5f, L, 0.5f, 0.0f);
    s_p.vy = -3.0f;
    CHECK_EQ_INT(ride_get_on(&s_r, a, &s_p), 1);
    CHECK_EQ_INT(s_r.riding, a);
    CHECK_NEAR(s_p.x, 0.5f, 1e-6f);
    CHECK_NEAR(s_p.z, 0.5f, 1e-6f);
    CHECK_NEAR(s_p.y, L - RIDE_BOAT_SEAT, 1e-5f);
    CHECK_NEAR(s_p.vy, 0.0f, 1e-6f);
    CHECK_EQ_INT(s_p.on_ground, 1);
    CHECK_EQ_INT(ride_get_on(&s_r, b, &s_p), 0);
    CHECK_EQ_INT(s_r.riding, a);
    /* It moved: ride_seat() follows it. */
    s_r.vs.v[a].x = 2.25f;
    ride_seat(&s_r, &s_p);
    CHECK_NEAR(s_p.x, 2.25f, 1e-6f);

    s_r.riding = -1;
    CHECK_EQ_INT(ride_get_on(&s_r, b, &s_p), 1);
    CHECK_NEAR(s_p.y, L - RIDE_CART_SEAT, 1e-5f);
    s_r.riding = -1;
    CHECK_EQ_INT(ride_get_on(&s_r, -1, &s_p), 0);
    CHECK_EQ_INT(ride_get_on(&s_r, VEHICLE_MAX, &s_p), 0);
    CHECK_EQ_INT(ride_get_on(&s_r, b + 1, &s_p), 0); /* a free slot */
    ride_seat(&s_r, &s_p); /* riding none: p left alone */
    CHECK_NEAR(s_p.y, L - RIDE_CART_SEAT, 1e-5f);
}

/* Out: on its right, else its left (then in front, behind, a step up),
 * else on top. */
static void test_ride_get_off(void)
{
    int a, y;

    ground();
    a = vehicle_add(&s_r.vs, &s_w, VEHICLE_BOAT, 0.5f, L, 0.5f, 0.0f); /* facing -z: right is +x */
    ride_get_on(&s_r, a, &s_p);
    ride_get_off(&s_r, &s_w, &s_p);
    CHECK_EQ_INT(s_r.riding, -1);
    CHECK_NEAR(s_p.x, 0.5f + GAP, 1e-5f);
    CHECK_NEAR(s_p.z, 0.5f, 1e-5f);
    CHECK_NEAR(s_p.y, (float)L, 1e-5f);
    CHECK_EQ_INT(s_p.on_ground, 0);

    world_set(&s_w, 1, L, 0, BLOCK_STONE);
    world_set(&s_w, 1, L + 1, 0, BLOCK_STONE);
    ride_get_on(&s_r, a, &s_p);
    ride_get_off(&s_r, &s_w, &s_p);
    CHECK_NEAR(s_p.x, 0.5f - GAP, 1e-5f);

    /* Facing east, its right is +z. */
    ground();
    a = vehicle_add(&s_r.vs, &s_w, VEHICLE_BOAT, 0.5f, L, 0.5f, EAST);
    ride_get_on(&s_r, a, &s_p);
    ride_get_off(&s_r, &s_w, &s_p);
    CHECK_NEAR(s_p.x, 0.5f, 1e-4f);
    CHECK_NEAR(s_p.z, 0.5f + GAP, 1e-4f);

    /* Walled in on all four sides, two high and a step up: on top. */
    ground();
    a = vehicle_add(&s_r.vs, &s_w, VEHICLE_BOAT, 0.5f, L, 0.5f, 0.0f);
    for (y = L; y <= L + 2; y++) {
        world_set(&s_w, 1, y, 0, BLOCK_STONE);
        world_set(&s_w, -1, y, 0, BLOCK_STONE);
        world_set(&s_w, 0, y, 1, BLOCK_STONE);
        world_set(&s_w, 0, y, -1, BLOCK_STONE);
    }
    ride_get_on(&s_r, a, &s_p);
    ride_get_off(&s_r, &s_w, &s_p);
    CHECK_NEAR(s_p.x, 0.5f, 1e-6f);
    CHECK_NEAR(s_p.y, L + VEHICLE_BOAT_HIGH, 1e-5f);
    ride_get_off(&s_r, &s_w, &s_p); /* riding none: nothing */
    CHECK_NEAR(s_p.y, L + VEHICLE_BOAT_HIGH, 1e-5f);
}

/* Three hits break it; breaking the one ridden gets the rider out. */
static void test_ride_hit(void)
{
    int a;

    ground();
    a = vehicle_add(&s_r.vs, &s_w, VEHICLE_CART, 0.5f, L, 0.5f, 0.0f);
    CHECK_EQ_INT(ride_hit(&s_r, &s_w, a, &s_p), 0);
    CHECK_EQ_INT(ride_hit(&s_r, &s_w, a, &s_p), 0);
    CHECK_EQ_INT(s_r.vs.v[a].hits, 2);
    CHECK_NEAR(s_r.vs.v[a].since_hit, 0.0f, 1e-6f);
    CHECK_EQ_INT(ride_hit(&s_r, &s_w, a, &s_p), 1);
    CHECK_EQ_INT(s_r.vs.v[a].kind, VEHICLE_NONE);
    CHECK_EQ_INT(ride_hit(&s_r, &s_w, a, &s_p), 0); /* gone */
    CHECK_EQ_INT(ride_hit(&s_r, &s_w, -1, &s_p), 0);
    CHECK_EQ_INT(ride_hit(&s_r, &s_w, VEHICLE_MAX, &s_p), 0);

    a = vehicle_add(&s_r.vs, &s_w, VEHICLE_BOAT, 0.5f, L, 0.5f, 0.0f);
    ride_get_on(&s_r, a, &s_p);
    ride_hit(&s_r, &s_w, a, &s_p);
    ride_hit(&s_r, &s_w, a, &s_p);
    CHECK_EQ_INT(s_r.riding, a);
    CHECK_EQ_INT(ride_hit(&s_r, &s_w, a, &s_p), 1);
    CHECK_EQ_INT(s_r.riding, -1);
    CHECK_NEAR(s_p.x, 0.5f + GAP, 1e-5f);
    CHECK_EQ_INT(vehicles_live(&s_r.vs), 0);
}

static void test_ride_pad(void)
{
    CHECK_NEAR(ride_pad(0), 0.0f, 1e-6f);
    CHECK_NEAR(ride_pad(15), 0.0f, 1e-6f);
    CHECK_NEAR(ride_pad(-15), 0.0f, 1e-6f);
    CHECK_NEAR(ride_pad(16), 16.0f / 150.0f, 1e-6f);
    CHECK_NEAR(ride_pad(75), 0.5f, 1e-6f);
    CHECK_NEAR(ride_pad(-75), -0.5f, 1e-6f);
    CHECK_NEAR(ride_pad(150), 1.0f, 1e-6f);
    CHECK_NEAR(ride_pad(156), 1.0f, 1e-6f);
    CHECK_NEAR(ride_pad(-156), -1.0f, 1e-6f);
}

/* A boat: up pushes, right turns. A cart: up pushes the way the camera
 * looks along the track; it never turns. */
static void test_ride_controls(void)
{
    Vehicle v;
    float push, turn;

    v.kind = VEHICLE_BOAT;
    v.yaw = 1.0f;
    ride_controls(&v, 0.7f, -0.3f, 2.5f, &push, &turn);
    CHECK_NEAR(push, 0.7f, 1e-6f);
    CHECK_NEAR(turn, -0.3f, 1e-6f);

    v.kind = VEHICLE_CART;
    v.yaw = EAST;
    ride_controls(&v, 0.8f, 1.0f, EAST, &push, &turn);
    CHECK_NEAR(push, 0.8f, 1e-5f);
    CHECK_NEAR(turn, 0.0f, 1e-6f);
    ride_controls(&v, 0.8f, 0.0f, -EAST, &push, &turn); /* looking back along it */
    CHECK_NEAR(push, -0.8f, 1e-5f);
    ride_controls(&v, 0.8f, 0.0f, 0.0f, &push, &turn); /* looking across it */
    CHECK_NEAR(push, 0.0f, 1e-5f);
    ride_controls(&v, 1.0f, 0.0f, EAST + 0.5f, &push, &turn);
    CHECK_NEAR(push, cosf(0.5f), 1e-5f);
}

void test_ride(void)
{
    test_ride_kinds();
    test_ride_place_water();
    test_ride_place_land();
    test_ride_place_cart();
    test_ride_get_on();
    test_ride_get_off();
    test_ride_hit();
    test_ride_pad();
    test_ride_controls();
}
