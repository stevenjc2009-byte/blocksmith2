#include <math.h>
#include <string.h>

#include "block.h"
#include "light.h"
#include "ride.h"
#include "test.h"
#include "vehicle_mesh.h"

/* Row 6-06c: what boats and minecarts look like (vehicle_mesh.h): how
 * many boxes, red while hurt, torch light, turned by their yaw, which are
 * drawn (range, behind, the nearest VEHICLE_DRAWN_MAX, nearest first) and
 * when their light is worked out again. */

#define L 64
#define EAST 1.5707963f
#define BOAT_VERTS (VEHICLE_BOAT_PARTS * MESH_BLOCK_VERTS)
#define CART_VERTS (VEHICLE_CART_PARTS * MESH_BLOCK_VERTS)
#define BOW 3 /* k_boat's bow, its fourth box */

static World s_w;
static Vehicles s_vs;
static MeshVertex s_out[VEHICLES_VERTS_MAX];

static Vehicle *put(int i, int kind, float x, float y, float z, float yaw)
{
    Vehicle *v = &s_vs.v[i];

    memset(v, 0, sizeof *v);
    v->kind = kind;
    v->x = x;
    v->y = y;
    v->z = z;
    v->yaw = yaw;
    v->light = 0.5f;
    v->since_hit = 2.0f;
    return v;
}

/* Vertices out[from, to) all with g == r * want (r > 0). */
static int tinted(int from, int to, float want)
{
    int k, ok = 1;

    for (k = from; k < to; k++)
        ok &= s_out[k].r > 0.0f && fabsf(s_out[k].g - s_out[k].r * want) < 1e-5f &&
              fabsf(s_out[k].b - s_out[k].r * want) < 1e-5f;
    return ok;
}

static int all_t(int n, float want)
{
    int k, ok = 1;

    for (k = 0; k < n; k++)
        ok &= fabsf(s_out[k].t - want) < 1e-6f;
    return ok;
}

/* Vertices out[from, to) inside the box lo..hi. */
static int inside(int from, int to, const float lo[3], const float hi[3])
{
    int k, ok = 1;

    for (k = from; k < to; k++)
        ok &= s_out[k].x >= lo[0] - 1e-4f && s_out[k].x <= hi[0] + 1e-4f && s_out[k].y >= lo[1] - 1e-4f &&
              s_out[k].y <= hi[1] + 1e-4f && s_out[k].z >= lo[2] - 1e-4f && s_out[k].z <= hi[2] + 1e-4f;
    return ok;
}

static void test_vehicle_mesh_parts(void)
{
    static const float boat_lo[3] = { 9.4f, 20.0f, -5.6f }, boat_hi[3] = { 10.6f, 20.6f, -4.4f };
    static const float cart_lo[3] = { 9.55f, 20.0f, -5.45f }, cart_hi[3] = { 10.45f, 20.7f, -4.55f };
    Vehicle *v;

    vehicles_init(&s_vs);
    v = put(0, VEHICLE_BOAT, 10.0f, 20.0f, -5.0f, 0.0f);
    CHECK_EQ_INT(vehicle_mesh(s_out, v), BOAT_VERTS);
    CHECK_EQ_INT(inside(0, BOAT_VERTS, boat_lo, boat_hi), 1); /* its half and height */
    v->kind = VEHICLE_CART;
    CHECK_EQ_INT(vehicle_mesh(s_out, v), CART_VERTS);
    CHECK_EQ_INT(inside(0, CART_VERTS, cart_lo, cart_hi), 1);
    v->kind = VEHICLE_NONE;
    CHECK_EQ_INT(vehicle_mesh(s_out, v), 0);
    v->kind = 7; /* not a kind */
    CHECK_EQ_INT(vehicle_mesh(s_out, v), 0);
}

/* Red (green and blue at CREATURE_HURT_TINT of red) for RIDE_HURT_TIME
 * after a hit; its torch light in every vertex, none if not worked out. */
static void test_vehicle_mesh_tint(void)
{
    Vehicle *v;

    vehicles_init(&s_vs);
    v = put(0, VEHICLE_CART, 0.0f, 0.0f, 0.0f, 0.0f);
    v->hits = 1;
    v->since_hit = 0.1f;
    CHECK_EQ_INT(vehicle_mesh(s_out, v), CART_VERTS);
    CHECK_EQ_INT(tinted(0, CART_VERTS, CREATURE_HURT_TINT), 1);
    v->since_hit = RIDE_HURT_TIME + 0.01f;
    vehicle_mesh(s_out, v);
    CHECK_EQ_INT(tinted(0, CART_VERTS, 1.0f), 1);
    v->hits = 0;
    v->since_hit = 0.0f; /* never hit: not red */
    vehicle_mesh(s_out, v);
    CHECK_EQ_INT(tinted(0, CART_VERTS, 1.0f), 1);

    v->light = 0.7f;
    vehicle_mesh(s_out, v);
    CHECK_EQ_INT(all_t(CART_VERTS, 0.7f), 1);
    v->light = -1.0f;
    vehicle_mesh(s_out, v);
    CHECK_EQ_INT(all_t(CART_VERTS, 0.0f), 1);
}

/* The bow points the way it faces: yaw 0 along -z, a quarter turn +x. */
static void test_vehicle_mesh_turn(void)
{
    static const float north_lo[3] = { 4.5f, 2.1f, 6.4f }, north_hi[3] = { 5.5f, 2.55f, 6.5f };
    static const float east_lo[3] = { 5.5f, 2.1f, 6.5f }, east_hi[3] = { 5.6f, 2.55f, 7.5f };
    Vehicle *v;

    vehicles_init(&s_vs);
    v = put(0, VEHICLE_BOAT, 5.0f, 2.0f, 7.0f, 0.0f);
    vehicle_mesh(s_out, v);
    CHECK_EQ_INT(inside(BOW * MESH_BLOCK_VERTS, (BOW + 1) * MESH_BLOCK_VERTS, north_lo, north_hi), 1);
    v->yaw = EAST;
    vehicle_mesh(s_out, v);
    CHECK_EQ_INT(inside(BOW * MESH_BLOCK_VERTS, (BOW + 1) * MESH_BLOCK_VERTS, east_lo, east_hi), 1);
}

/* Which are drawn: within range, not too far behind, the nearest
 * VEHICLE_DRAWN_MAX, nearest first. */
static void test_vehicles_build(void)
{
    Camera cam = { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f }; /* looking along -z */
    int k, ok = 1;

    vehicles_init(&s_vs);
    put(3, VEHICLE_BOAT, 0.0f, 0.0f, -5.0f, 0.0f);                       /* ahead */
    put(9, VEHICLE_BOAT, 0.0f, 0.0f, VEHICLE_DRAW_BEHIND + 3.0f, 0.0f);  /* too far behind */
    put(12, VEHICLE_CART, 0.0f, 0.0f, VEHICLE_DRAW_BEHIND - 0.5f, 0.0f); /* a little behind */
    put(20, VEHICLE_BOAT, 0.0f, 0.0f, -VEHICLE_DRAW_RANGE - 1.0f, 0.0f); /* out of range */
    CHECK_EQ_INT(vehicles_build(&s_vs, &cam, s_out), BOAT_VERTS + CART_VERTS);
    CHECK_NEAR(s_out[0].z, VEHICLE_DRAW_BEHIND - 0.5f, 0.5f); /* the nearer, the cart, first */
    CHECK_NEAR(s_out[CART_VERTS].z, -5.0f, 0.7f);

    /* Twenty ahead, the farthest in the first slots: the twelve nearest. */
    vehicles_init(&s_vs);
    for (k = 0; k < 20; k++)
        put(k, VEHICLE_BOAT, 0.0f, 0.0f, -20.0f + (float)k, 0.0f);
    CHECK_EQ_INT(vehicles_build(&s_vs, &cam, s_out), VEHICLE_DRAWN_MAX * BOAT_VERTS);
    for (k = 0; k < VEHICLE_DRAWN_MAX; k++)
        ok &= fabsf(s_out[k * BOAT_VERTS].z - (-1.0f - (float)k)) < 0.7f;
    CHECK_EQ_INT(ok, 1);
    vehicles_init(&s_vs);
    CHECK_EQ_INT(vehicles_build(&s_vs, &cam, s_out), 0);
}

/* Light is worked out for a new one, again when it moves to another cell
 * or a torch is put or taken, never in a chunk not loaded, and anyway
 * once every VEHICLE_MAX calls. */
static void test_vehicles_relight(void)
{
    Vehicle *v;
    int k, calls;

    test_world_cleared(&s_w);
    for (k = -8; k <= 8; k++) {
        int x;

        for (x = -8; x <= 8; x++)
            world_set(&s_w, x, L - 1, k, BLOCK_STONE);
    }
    world_set(&s_w, 0, L, 0, BLOCK_TORCH);
    vehicles_init(&s_vs);
    v = put(5, VEHICLE_BOAT, 2.5f, (float)L, 0.5f, 0.0f);
    v->light = -1.0f;
    vehicles_relight(&s_vs, &s_w);
    CHECK_EQ_INT(v->light > 0.0f, 1);
    CHECK_NEAR(v->light, light_brightness(light_world_level(&s_w, 2, L, 0)), 1e-6);
    CHECK_EQ_INT(v->lit_at[0] == 2 && v->lit_at[1] == L && v->lit_at[2] == 0, 1);

    /* Standing still, nothing changed: kept, but worked out again within
     * VEHICLE_MAX calls, and then not again for VEHICLE_MAX - 1. */
    v->light = 0.123f;
    for (calls = 1; calls <= VEHICLE_MAX; calls++) {
        vehicles_relight(&s_vs, &s_w);
        if (v->light != 0.123f)
            break;
    }
    CHECK_EQ_INT(calls <= VEHICLE_MAX, 1);
    v->light = 0.123f;
    for (k = 0; k < VEHICLE_MAX - 1; k++)
        vehicles_relight(&s_vs, &s_w);
    CHECK_NEAR(v->light, 0.123f, 1e-7);
    vehicles_relight(&s_vs, &s_w);
    CHECK_NEAR(v->light, light_brightness(light_world_level(&s_w, 2, L, 0)), 1e-6);

    /* A torch put beside it: worked out again at once. */
    v->light = 0.123f;
    world_set(&s_w, 3, L, 1, BLOCK_TORCH);
    vehicles_relight(&s_vs, &s_w);
    CHECK_NEAR(v->light, light_brightness(light_world_level(&s_w, 2, L, 0)), 1e-6);

    /* Moved to another cell: at once. */
    v->light = 0.123f;
    v->x = -6.5f;
    vehicles_relight(&s_vs, &s_w);
    CHECK_EQ_INT(v->lit_at[0], -7);
    CHECK_NEAR(v->light, light_brightness(light_world_level(&s_w, -7, L, 0)), 1e-6);

    /* Overnight 11-30: under a roof, the sky's light comes in dimmer. */
    for (k = -8; k <= 8; k++) {
        int x;

        for (x = -8; x <= 8; x++)
            world_set(&s_w, x, L + 3, k, BLOCK_STONE);
    }
    v->lit_at[0] = 99;
    vehicles_relight(&s_vs, &s_w);
    CHECK_NEAR(v->light, light_world_t(&s_w, -7, L, 0), 1e-6);
    CHECK_EQ_INT(light_t_sky(v->light) < 0.8f, 1); /* 2 in from the edge */

    /* In a chunk not loaded: never. */
    v->x = 200.5f;
    v->z = 200.5f;
    v->light = -1.0f;
    for (k = 0; k < VEHICLE_MAX + 1; k++)
        vehicles_relight(&s_vs, &s_w);
    CHECK_NEAR(v->light, -1.0f, 1e-7);
}

void test_vehicle_mesh(void)
{
    test_vehicle_mesh_parts();
    test_vehicle_mesh_tint();
    test_vehicle_mesh_turn();
    test_vehicles_build();
    test_vehicles_relight();
}
