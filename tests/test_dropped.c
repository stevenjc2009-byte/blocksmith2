#include <math.h>
#include <string.h>

#include "bag.h"
#include "block.h"
#include "dropped.h"
#include "hotbar.h"
#include "item.h"
#include "light.h"
#include "mesh.h"
#include "test.h"

/* Row 5-05: what a broken block drops (dropped.c): popping out, falling,
 * landing, water, walls, unloaded chunks, its time running out, being
 * picked up into stacks, and its picture. */

static World s_w;

/* The cleared small world with a stone floor at y 10 from -3 to 3. */
static void floor_world(void)
{
    int x, z;

    test_world_cleared(&s_w);
    for (z = -3; z <= 3; z++)
        for (x = -3; x <= 3; x++)
            world_set(&s_w, x, 10, z, BLOCK_STONE);
}

static int held_of(const Dropped *d, int id)
{
    int k, n = 0;

    for (k = 0; k < DROPPED_MAX; k++)
        if (d->d[k].live && d->d[k].id == id)
            n += d->d[k].count;
    return n;
}

static void run(Dropped *d, float seconds)
{
    int k, n = (int)(seconds * 30.0f + 0.5f);

    for (k = 0; k < n; k++)
        dropped_step(d, &s_w, 1.0f / 30.0f);
}

/* One drop of id at rest at (x, y, z), standing still. */
static DroppedItem *still(Dropped *d, float x, float y, float z, int id, int n)
{
    dropped_init(d);
    dropped_pop(d, x, y, z, id, n);
    d->d[0].vx = d->d[0].vy = d->d[0].vz = 0.0f;
    return &d->d[0];
}

static void test_pop(void)
{
    Dropped d, e;

    dropped_init(&d);
    /* Nothing for air, water, no such id, or no number. */
    dropped_pop(&d, 0.5f, 11.0f, 0.5f, BLOCK_AIR, 1);
    dropped_pop(&d, 0.5f, 11.0f, 0.5f, BLOCK_WATER, 1);
    dropped_pop(&d, 0.5f, 11.0f, 0.5f, BLOCK_FLOW_3, 1);
    dropped_pop(&d, 0.5f, 11.0f, 0.5f, TEST_NO_BLOCK, 1); /* blk-: none, whatever BLOCK_COUNT */
    dropped_pop(&d, 0.5f, 11.0f, 0.5f, ITEM_END, 1);
    dropped_pop(&d, 0.5f, 11.0f, 0.5f, BLOCK_DIRT, 0);
    dropped_pop(&d, 0.5f, 11.0f, 0.5f, BLOCK_DIRT, -3);
    CHECK_EQ_INT(dropped_live(&d), 0);
    /* One: hops up, a little sideways, its light not worked out yet. */
    dropped_pop(&d, 0.5f, 11.0f, 0.5f, BLOCK_DIRT, 1);
    CHECK_EQ_INT(dropped_live(&d) == 1 && d.d[0].id == BLOCK_DIRT && d.d[0].count == 1, 1);
    CHECK_NEAR(d.d[0].vy, DROPPED_HOP, 1e-6);
    CHECK_EQ_INT(fabsf(d.d[0].vx) <= DROPPED_POP_SPEED && fabsf(d.d[0].vz) <= DROPPED_POP_SPEED, 1);
    CHECK_EQ_INT(d.d[0].t < 0.0f && d.d[0].age == 0.0f, 1);
    /* Near enough and the same: one stack. Too far, or another kind: not. */
    dropped_pop(&d, 1.2f, 11.0f, 0.5f, BLOCK_DIRT, 2);
    CHECK_EQ_INT(dropped_live(&d) == 1 && d.d[0].count == 3, 1);
    dropped_pop(&d, 2.0f, 11.0f, 0.5f, BLOCK_DIRT, 1);
    dropped_pop(&d, 0.5f, 11.0f, 0.5f, BLOCK_STONE, 1);
    CHECK_EQ_INT(dropped_live(&d), 3);
    /* Too many for the stack: a new one. */
    dropped_pop(&d, 0.5f, 11.0f, 0.5f, BLOCK_DIRT, 62);
    CHECK_EQ_INT(dropped_live(&d) == 4 && d.d[0].count == 3, 1);
    CHECK_EQ_INT(held_of(&d, BLOCK_DIRT), 66);
    /* More than a stack at once: stacks of STACK_MAX and the rest. */
    dropped_pop(&d, 10.5f, 11.0f, 10.5f, BLOCK_COBBLESTONE, 150);
    CHECK_EQ_INT(dropped_live(&d), 7);
    CHECK_EQ_INT(held_of(&d, BLOCK_COBBLESTONE), 150);
    CHECK_EQ_INT(d.d[4].count == 64 && d.d[5].count == 64 && d.d[6].count == 22, 1);
    /* An apple is an item like any other. */
    dropped_pop(&d, -10.5f, 11.0f, 0.5f, ITEM_APPLE, 1);
    CHECK_EQ_INT(held_of(&d, ITEM_APPLE), 1);
    /* The same pops go the same way; two pops not. */
    dropped_init(&e);
    dropped_pop(&e, 0.5f, 11.0f, 0.5f, BLOCK_DIRT, 1);
    dropped_pop(&e, 9.5f, 11.0f, 0.5f, BLOCK_DIRT, 1);
    CHECK_EQ_INT(e.d[0].vx == d.d[0].vx && e.d[0].vz == d.d[0].vz, 1);
    CHECK_EQ_INT(e.d[1].vx != e.d[0].vx || e.d[1].vz != e.d[0].vz, 1);
}

static void test_full(void)
{
    Dropped d;
    int k;

    dropped_init(&d);
    for (k = 0; k < DROPPED_MAX; k++)
        dropped_pop(&d, (float)k * 4.0f, 11.0f, 0.5f, BLOCK_STONE, 1);
    CHECK_EQ_INT(dropped_live(&d), DROPPED_MAX);
    for (k = 0; k < DROPPED_MAX; k++)
        d.d[k].age = (float)k;
    d.d[17].age = 200.0f;
    /* No room, none to join (bugs-7: four apart, more than DROPPED_COMPACT): the oldest of the least worth makes way. */
    dropped_pop(&d, -20.0f, 11.0f, 0.5f, BLOCK_LOG, 1);
    CHECK_EQ_INT(dropped_live(&d), DROPPED_MAX);
    CHECK_EQ_INT(d.d[17].id == BLOCK_LOG && d.d[17].age == 0.0f, 1);
    CHECK_EQ_INT(held_of(&d, BLOCK_STONE), DROPPED_MAX - 1);
}

static void test_fall(void)
{
    Dropped d;
    DroppedItem *p;

    floor_world();
    dropped_init(&d);
    dropped_pop(&d, 0.5f, 12.0f, 0.5f, BLOCK_DIRT, 1);
    p = &d.d[0];
    run(&d, 0.1f);
    CHECK_EQ_INT(p->y > 12.0f, 1); /* hopped up first */
    run(&d, 2.9f);
    CHECK_NEAR(p->y, 11.0, 1e-6); /* on the floor */
    CHECK_EQ_INT(p->vy == 0.0f && fabsf(p->vx) < 0.01f && fabsf(p->vz) < 0.01f, 1);
    CHECK_EQ_INT(p->x > -0.5f && p->x < 1.5f && p->z > -0.5f && p->z < 1.5f, 1);
    CHECK_NEAR(p->age, 3.0, 1e-3);
    /* Off the edge of the floor: out of the world, gone. */
    dropped_pop(&d, 20.5f, 12.0f, 20.5f, BLOCK_DIRT, 1);
    run(&d, 10.0f);
    CHECK_EQ_INT(dropped_live(&d), 1);
    CHECK_EQ_INT(d.d[0].live && d.d[0].y == 11.0f, 1);
    /* A long fall: no faster than DROPPED_FALL_MAX (uncapped, 3.5 s from the
     * hop would be 53.5 blocks a second). */
    dropped_init(&d);
    dropped_pop(&d, 20.5f, 120.0f, 20.5f, BLOCK_DIRT, 1);
    run(&d, 3.5f);
    CHECK_EQ_INT(d.d[0].live, 1);
    CHECK_NEAR(d.d[0].vy, -DROPPED_FALL_MAX, 1e-4);
}

static void test_wall_and_push(void)
{
    Dropped d;
    DroppedItem *p;

    floor_world();
    world_set(&s_w, 2, 11, 0, BLOCK_STONE);
    p = still(&d, 0.5f, 11.0f, 0.5f, BLOCK_DIRT, 1);
    p->vx = 20.0f;
    run(&d, 1.0f);
    CHECK_EQ_INT(p->x > 1.7f && p->x <= 2.0f - DROPPED_SIZE * 0.5f, 1); /* stopped by the wall */
    CHECK_NEAR(p->y, 11.0, 1e-6);
    /* A block put where it lies: up on top of it. */
    world_set(&s_w, (int)floorf(p->x), 11, 0, BLOCK_DIRT);
    run(&d, 1.0f / 30.0f);
    CHECK_NEAR(p->y, 12.0, 1e-6);
    run(&d, 1.0f);
    CHECK_NEAR(p->y, 12.0, 1e-6);
    /* A wall the other way, across z. */
    floor_world();
    world_set(&s_w, 0, 11, 2, BLOCK_STONE);
    p = still(&d, 0.5f, 11.0f, 0.5f, BLOCK_DIRT, 1);
    p->vz = 20.0f;
    run(&d, 1.0f);
    CHECK_EQ_INT(p->z > 1.7f && p->z <= 2.0f - DROPPED_SIZE * 0.5f, 1);
    /* A wall only as high as its top (its foot clear below it). */
    floor_world();
    world_set(&s_w, 2, 12, 0, BLOCK_STONE);
    p = still(&d, 0.5f, 11.9f, 0.5f, BLOCK_DIRT, 1);
    p->vx = 20.0f;
    run(&d, 0.1f);
    CHECK_EQ_INT(p->x > 1.7f && p->x <= 2.0f - DROPPED_SIZE * 0.5f, 1);
    /* Thrown up under a ceiling: its top stops below it. */
    {
        float top = 0.0f;
        int k;

        floor_world();
        world_set(&s_w, 0, 12, 0, BLOCK_STONE);
        p = still(&d, 0.5f, 11.0f, 0.5f, BLOCK_DIRT, 1);
        p->vy = 10.0f;
        for (k = 0; k < 15; k++) {
            run(&d, 1.0f / 30.0f);
            top = p->y > top ? p->y : top;
        }
        CHECK_EQ_INT(top > 11.5f && top < 12.0f - DROPPED_SIZE, 1);
    }
}

static void test_in_water(void)
{
    Dropped d;
    DroppedItem *p;
    int y;

    floor_world();
    for (y = 11; y <= 14; y++)
        world_set(&s_w, 2, y, 2, BLOCK_WATER);
    p = still(&d, 2.5f, 14.5f, 2.5f, BLOCK_SAND, 1);
    run(&d, 1.0f / 30.0f); /* a quarter of gravity, under the cap at first */
    CHECK_NEAR(p->vy, -DROPPED_GRAVITY * 0.25f / 30.0f, 1e-4);
    run(&d, 29.0f / 30.0f);
    CHECK_EQ_INT(p->vy < 0.0f && p->vy >= -DROPPED_SINK, 1); /* sinking slowly */
    CHECK_EQ_INT(p->y >= 14.0f - 1e-4f && p->y < 14.5f, 1);
    run(&d, 10.0f);
    CHECK_NEAR(p->y, 11.0, 1e-6); /* on the bottom */
}

static void test_unloaded_and_life(void)
{
    Dropped d;
    DroppedItem *p;

    floor_world();
    /* In a chunk not loaded: it waits, not moving or getting older. */
    dropped_init(&d);
    dropped_pop(&d, 100.5f, 40.0f, 0.5f, BLOCK_DIRT, 1);
    p = &d.d[0];
    run(&d, 5.0f);
    CHECK_EQ_INT(p->live && p->y == 40.0f && p->age == 0.0f && p->vy == DROPPED_HOP, 1);
    /* Its time up: gone. */
    p = still(&d, 0.5f, 11.0f, 0.5f, BLOCK_DIRT, 1);
    p->age = DROPPED_LIFE - 0.1f;
    run(&d, 1.0f / 30.0f);
    CHECK_EQ_INT(p->live, 1);
    run(&d, 0.2f);
    CHECK_EQ_INT(dropped_live(&d), 0);
}

/* A drop of n dirt at (x, y, z), old enough to pick up; picked up by a
 * player standing at (0.5, 11, 0.5) into hb and bag: how many. */
static int pick(Hotbar *hb, Bag *bag, float x, float y, float z, int n, float age)
{
    Dropped d;

    still(&d, x, y, z, BLOCK_DIRT, n)->age = age;
    return dropped_pickup(&d, hb, bag, 0.5f, 11.0f, 0.5f);
}

static void test_pickup(void)
{
    Dropped d;
    Hotbar hb;
    Bag bag;
    int s;

    hotbar_init(&hb);
    bag_init(&bag);
    item_lose_all(&hb, &bag);
    CHECK_EQ_INT(pick(&hb, &bag, 0.5f, 11.0f, 0.5f, 3, 0.4f), 0); /* too new */
    CHECK_EQ_INT(pick(&hb, &bag, 0.5f, 11.0f, 0.5f, 3, DROPPED_PICKUP_AFTER), 3);
    CHECK_EQ_INT(hb.block[0] == BLOCK_DIRT && hb.count[0] == 3, 1);
    /* Sideways reach. */
    CHECK_EQ_INT(pick(&hb, &bag, 0.5f + 1.29f, 11.0f, 0.5f, 1, 1.0f), 1);
    CHECK_EQ_INT(pick(&hb, &bag, 0.5f + 1.31f, 11.0f, 0.5f, 1, 1.0f), 0);
    CHECK_EQ_INT(pick(&hb, &bag, 0.5f, 11.0f, 0.5f - 1.31f, 1, 1.0f), 0);
    /* Half a block under the feet to half a block over the head. */
    CHECK_EQ_INT(pick(&hb, &bag, 0.5f, 10.5f, 0.5f, 1, 1.0f), 1);
    CHECK_EQ_INT(pick(&hb, &bag, 0.5f, 10.45f, 0.5f, 1, 1.0f), 0);
    CHECK_EQ_INT(pick(&hb, &bag, 0.5f, 13.25f, 0.5f, 1, 1.0f), 1);
    CHECK_EQ_INT(pick(&hb, &bag, 0.5f, 13.35f, 0.5f, 1, 1.0f), 0);
    CHECK_EQ_INT(hb.count[0], 6);
    /* Room for only some: the rest stays on the ground. */
    for (s = 0; s < HOTBAR_SLOTS; s++) {
        hb.block[s] = BLOCK_STONE;
        hb.count[s] = STACK_MAX;
    }
    for (s = 0; s < BAG_SLOTS; s++) {
        bag.block[s] = BLOCK_STONE;
        bag.count[s] = STACK_MAX;
    }
    hb.block[4] = BLOCK_DIRT;
    hb.count[4] = 60;
    still(&d, 0.5f, 11.0f, 0.5f, BLOCK_DIRT, 10)->age = 1.0f;
    CHECK_EQ_INT(dropped_pickup(&d, &hb, &bag, 0.5f, 11.0f, 0.5f), 4);
    CHECK_EQ_INT(hb.count[4], STACK_MAX);
    CHECK_EQ_INT(d.d[0].live && d.d[0].count == 6, 1);
    CHECK_EQ_INT(dropped_pickup(&d, &hb, &bag, 0.5f, 11.0f, 0.5f), 0);
    CHECK_EQ_INT(d.d[0].live && d.d[0].count == 6, 1);
}

static void test_build(void)
{
    static MeshVertex v[DROPPED_VERTS_MAX];
    Camera cam;
    Dropped d;
    DroppedItem *p;
    float bob;
    int k, n, off = 0;

    memset(&cam, 0, sizeof cam); /* yaw 0: facing north (-z) */
    floor_world();
    p = still(&d, 0.5f, 11.0f, 0.5f, BLOCK_DIRT, 1);
    bob = DROPPED_BOB * 0.5f; /* age 0, the first drop: half way up */
    n = dropped_build(&d, &cam, v);
    CHECK_EQ_INT(n, MESH_BLOCK_VERTS);
    for (k = 0; k < n; k++) {
        off += fabsf(v[k].x - 0.5f) > DROPPED_SIZE * 0.71f || fabsf(v[k].z - 0.5f) > DROPPED_SIZE * 0.71f;
        off += v[k].y < 11.0f + bob - 1e-4f || v[k].y > 11.0f + bob + DROPPED_SIZE + 1e-4f;
        off += v[k].t != 0.0f; /* not worked out yet: dark */
    }
    CHECK_EQ_INT(off, 0);
    /* A torch put down by it: the torch light reaches it. */
    run(&d, 1.0f / 30.0f);
    CHECK_EQ_INT(p->t >= 0.0f, 1);
    world_set(&s_w, 1, 11, 0, BLOCK_TORCH);
    run(&d, 1.0f / 30.0f);
    CHECK_EQ_INT(p->t > 0.0f, 1);
    n = dropped_build(&d, &cam, v);
    CHECK_EQ_INT(v[0].t == p->t && v[n - 1].t == p->t, 1);
    CHECK_EQ_INT(light_t_sky(p->t) > 0.99f, 1); /* overnight 11-30: open sky */
    for (k = -3; k <= 3; k++) { /* and under a roof, dimmer */
        for (n = -3; n <= 3; n++)
            world_set(&s_w, n, 13, k, BLOCK_STONE);
    }
    p->lit_age = DROPPED_LIGHT_REFRESH;
    run(&d, 1.0f / 30.0f);
    CHECK_NEAR(p->t, light_world_t(&s_w, 0, 11, 0), 1e-6);
    CHECK_EQ_INT(light_t_sky(p->t) < 0.9f, 1);
    /* An item: a picture facing the camera, DROPPED_ITEM_SIZE across. */
    p = still(&d, 0.5f, 11.0f, 0.5f, ITEM_APPLE, 1);
    n = dropped_build(&d, &cam, v);
    CHECK_EQ_INT(n, MESH_FACE_VERTS);
    for (k = 0; k < n; k++) {
        off += fabsf(fabsf(v[k].x - 0.5f) - DROPPED_ITEM_SIZE * 0.5f) > 1e-4f;
        off += fabsf(fabsf(v[k].y - (11.0f + bob + DROPPED_ITEM_SIZE * 0.5f)) -
                     DROPPED_ITEM_SIZE * 0.5f) > 1e-4f;
        off += fabsf(v[k].z - 0.5f) > 1e-4f;
    }
    CHECK_EQ_INT(off, 0);
    /* A torch: its own shape, and many at once all fit. */
    still(&d, 0.5f, 11.0f, 0.5f, BLOCK_TORCH, 1);
    CHECK_EQ_INT(dropped_build(&d, &cam, v), 30);
    /* blk-: a lantern, its own shape, glowing by itself as a torch does. */
    still(&d, 0.5f, 11.0f, 0.5f, BLOCK_LANTERN, 1);
    n = dropped_build(&d, &cam, v);
    CHECK_EQ_INT(n == MESH_LANTERN_VERTS && v[0].t == 1.0f && v[n - 1].t == 1.0f, 1);
    dropped_init(&d);
    for (k = 0; k < DROPPED_MAX; k++)
        dropped_pop(&d, (float)k * 2.0f - 30.0f, 11.0f, 0.5f, BLOCK_LOG, 1);
    CHECK_EQ_INT(dropped_build(&d, &cam, v), DROPPED_MAX * MESH_BLOCK_VERTS);
    /* shp-: the most a drop is drawn with (a fence: a post and two rails), all at once. */
    dropped_init(&d);
    for (k = 0; k < DROPPED_MAX; k++)
        dropped_pop(&d, (float)k * 2.0f - 30.0f, 11.0f, 0.5f, BLOCK_OAK_FENCE, 1);
    CHECK_EQ_INT(dropped_build(&d, &cam, v), DROPPED_VERTS_MAX);
}

/* At most DROPPED_LIGHTS_A_STEP torch lights a step, going round. */
static void test_relight(void)
{
    Dropped d;
    int k, lit, step;

    floor_world();
    dropped_init(&d);
    for (k = 0; k < 10; k++)
        dropped_pop(&d, (float)k * 2.0f - 9.5f, 20.0f, 0.5f, BLOCK_STONE, 1);
    for (step = 1; step <= 3; step++) {
        run(&d, 1.0f / 30.0f);
        for (k = 0, lit = 0; k < DROPPED_MAX; k++)
            lit += d.d[k].live && d.d[k].t >= 0.0f;
        CHECK_EQ_INT(lit, step * DROPPED_LIGHTS_A_STEP < 10 ? step * DROPPED_LIGHTS_A_STEP : 10);
    }
}

void test_dropped(void)
{
    test_pop();
    test_full();
    test_fall();
    test_wall_and_push();
    test_in_water();
    test_unloaded_and_life();
    test_pickup();
    test_build();
    test_relight();
}
