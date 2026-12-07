#include <math.h>

#include "block.h"
#include "enchant.h"
#include "fish.h"
#include "item.h"
#include "item_more.h"
#include "test.h"
#include "tool.h"
#include "water.h"

/* sto-: fishing (fish.h): a cast lands in water and floats; after 5 to 30
 * seconds a bite dips it for a second, and reeling in then catches; on
 * land, too late, or too far off, nothing is caught. */

#define DT 0.05f
#define POND_TOP 63 /* the water's top block */

static World s_w;
static const float k_eye[3] = { 0.5f, 66.6f, 4.5f };

/* A pond (x -8 .. 8, z -24 .. -1, y 60 .. POND_TOP) in stone, the land
 * round it stone up to POND_TOP. */
static void pond(void)
{
    int x, y, z;

    test_world_cleared(&s_w);
    for (z = -30; z < 30; z++)
        for (x = -30; x < 30; x++)
            for (y = 55; y <= POND_TOP; y++)
                world_set(&s_w, x, y, z,
                          y >= 60 && x >= -8 && x <= 8 && z >= -24 && z <= -1 ? BLOCK_WATER : BLOCK_STONE);
}

/* Steps until event ev or `steps` run out: the steps taken, or -1. */
static int until(Fish *f, int ev, int steps, float px, float pz)
{
    int k;

    for (k = 1; k <= steps; k++)
        if (fish_step(f, &s_w, px, k_eye[1] - 1.6f, pz, DT) == ev)
            return k;
    return -1;
}

/* Cast north, a little down, into the pond. */
static void cast_north(Fish *f)
{
    float fwd[3] = { 0.0f, -0.3f, -0.954f };

    fish_cast(f, k_eye[0], k_eye[1], k_eye[2], fwd);
}

static float lowest(const MeshVertex *v, int n)
{
    float y = 1e9f;
    int k;

    for (k = 0; k < n; k++)
        y = v[k].y < y ? v[k].y : y;
    return y;
}

static void casting(void)
{
    Fish f;
    Camera cam = { 0.5f, 66.6f, 4.5f, 0.0f, -0.2f };
    MeshVertex v[FISH_VERTS_MAX];
    float waited, floating;
    int k, count, steps;

    pond();
    fish_init(&f, 7u);
    CHECK_EQ_INT(fish_out(&f), 0);
    CHECK_EQ_INT(fish_step(&f, &s_w, 0.0f, 65.0f, 0.0f, DT), FISH_EV_NONE);
    CHECK_EQ_INT(fish_build(&f, &cam, 0.0f, 66.0f, 0.0f, 0.0f, v), 0);
    CHECK_EQ_INT(fish_reel(&f, &count) == BLOCK_AIR && count == 0, 1);
    cast_north(&f);
    CHECK_EQ_INT(fish_out(&f), 1);
    steps = until(&f, FISH_EV_SPLASH, 200, k_eye[0], k_eye[2]);
    CHECK_EQ_INT(steps > 0, 1);
    CHECK_EQ_INT(f.state, FISH_WAITING);
    CHECK_EQ_INT(f.z < -1.0f && f.z > -24.0f, 1); /* in the pond */
    CHECK_EQ_INT(fabsf(f.y - ((float)POND_TOP + water_height(BLOCK_WATER))) < 1e-4f, 1); /* on its top */
    CHECK_EQ_INT(f.wait >= FISH_WAIT_MIN && f.wait <= FISH_WAIT_MAX, 1);
    CHECK_EQ_INT(fish_build(&f, &cam, 0.8f, 66.2f, 4.0f, 0.5f, v), FISH_VERTS_MAX);
    floating = lowest(v, MESH_FACE_VERTS);
    CHECK_EQ_INT(v[0].t == 0.5f && v[FISH_VERTS_MAX - 1].t == 0.5f, 1);
    CHECK_EQ_INT(fabsf(v[MESH_FACE_VERTS].x - 0.8f) < 0.05f && fabsf(v[MESH_FACE_VERTS].y - 66.2f) < 0.05f,
                 1); /* the line starts at the rod's tip */
    /* Reeling in now catches nothing. */
    CHECK_EQ_INT(fish_reel(&f, &count) == BLOCK_AIR && count == 0 && !fish_out(&f), 1);

    /* Again, and wait for the bite: 5 to 30 seconds. */
    cast_north(&f);
    until(&f, FISH_EV_SPLASH, 200, k_eye[0], k_eye[2]);
    steps = until(&f, FISH_EV_BITE, 2000, k_eye[0], k_eye[2]);
    waited = (float)steps * DT;
    CHECK_EQ_INT(waited >= FISH_WAIT_MIN - DT && waited <= FISH_WAIT_MAX + DT, 1);
    CHECK_EQ_INT(f.state, FISH_BITE);
    fish_build(&f, &cam, 0.8f, 66.2f, 4.0f, 0.0f, v);
    CHECK_EQ_INT(fabsf(floating - FISH_DIP - lowest(v, MESH_FACE_VERTS)) < 1e-3f, 1); /* it dips */
    k = fish_reel(&f, &count);
    CHECK_EQ_INT(k != BLOCK_AIR && count >= 1 && item_slot_ok(k), 1);
    CHECK_EQ_INT(fish_out(&f), 0);

    /* Too slow: the bite passes, it floats again, and nothing is caught. */
    cast_north(&f);
    until(&f, FISH_EV_SPLASH, 200, k_eye[0], k_eye[2]);
    until(&f, FISH_EV_BITE, 2000, k_eye[0], k_eye[2]);
    for (k = 0; k < (int)(FISH_BITE_S / DT) + 1; k++)
        fish_step(&f, &s_w, k_eye[0], 65.0f, k_eye[2], DT);
    CHECK_EQ_INT(f.state, FISH_WAITING);
    CHECK_EQ_INT(f.wait >= FISH_WAIT_MIN - DT, 1);
    CHECK_EQ_INT(fish_reel(&f, &count), BLOCK_AIR);
}

static void nothing_caught(void)
{
    Fish f;
    float down[3] = { 0.0f, -0.6f, 0.8f }; /* south: onto the stone */
    int count;

    pond();
    fish_init(&f, 9u);
    fish_cast(&f, k_eye[0], k_eye[1], k_eye[2], down);
    CHECK_EQ_INT(until(&f, FISH_EV_SPLASH, 400, k_eye[0], k_eye[2]), -1);
    CHECK_EQ_INT(f.state, FISH_LANDED);
    CHECK_EQ_INT(fish_out(&f), 1);
    CHECK_EQ_INT(fish_reel(&f, &count) == BLOCK_AIR && count == 0, 1);
    /* Floating, then the water goes: it lies there, no bite comes. */
    cast_north(&f);
    until(&f, FISH_EV_SPLASH, 200, k_eye[0], k_eye[2]);
    world_set(&s_w, (int)floorf(f.x), POND_TOP, (int)floorf(f.z), BLOCK_AIR);
    world_set(&s_w, (int)floorf(f.x), POND_TOP - 1, (int)floorf(f.z), BLOCK_STONE);
    CHECK_EQ_INT(until(&f, FISH_EV_BITE, 1000, k_eye[0], k_eye[2]), -1);
    CHECK_EQ_INT(f.state, FISH_LANDED);
    /* Walking off: the line breaks. */
    pond();
    cast_north(&f);
    until(&f, FISH_EV_SPLASH, 200, k_eye[0], k_eye[2]);
    CHECK_EQ_INT(fish_step(&f, &s_w, k_eye[0], 64.0f, k_eye[2] + FISH_REACH, DT), FISH_EV_GONE);
    CHECK_EQ_INT(fish_out(&f), 0);
}

static void catches(void)
{
    Fish f;
    int roll, count, fish = 0, junk = 0, treasure = 0, ok = 1, id, k;

    for (roll = 0; roll < 100; roll++) {
        id = fish_catch(roll, (uint32_t)roll * 7u, &count);
        if (item_more_is_fish(id)) /* ITM-12: raw fish, salmon, puffer */
            fish++, ok &= count == 1;
        else if (id == ITEM_STICK || id == ITEM_STRING)
            junk++, ok &= count == 1;
        else if (ench_kind(id) != ENCH_NONE && tool_wooden(ench_strip(id)) == 0)
            treasure++, ok &= count == tool_uses(id) && count == TOOL_STONE_USES;
    }
    CHECK_EQ_INT(fish == 85 && junk == 10 && treasure == 5 && ok, 1);
    for (k = 0; k < 27; k++) { /* every pick gives an enchanted stone tool */
        id = fish_catch(99, (uint32_t)k, &count);
        ok &= ench_kind(id) != ENCH_NONE && ench_allowed(ench_strip(id), ench_kind(id));
    }
    CHECK_EQ_INT(ok, 1);
    /* Many bites: mostly fish. */
    fish = 0;
    fish_init(&f, 2026u);
    for (k = 0; k < 400; k++) {
        f.state = FISH_BITE;
        fish += item_more_is_fish(fish_reel(&f, &count));
    }
    CHECK_EQ_INT(fish > 300 && fish < 375, 1);
}

/* fxi-: with the bobber out and the rod in hand, L reels in before it
 * opens or shuts anything aimed at (survive.c); not with nothing out, or
 * with anything else in hand. */
static void reel_first(void)
{
    Fish f;
    int n;

    pond();
    fish_init(&f, 9u);
    CHECK_EQ_INT(fish_reels_first(&f, ITEM_FISHING_ROD), 0);
    cast_north(&f);
    CHECK_EQ_INT(fish_out(&f), 1);
    CHECK_EQ_INT(fish_reels_first(&f, ITEM_FISHING_ROD), 1);
    CHECK_EQ_INT(fish_reels_first(&f, BLOCK_DIRT), 0);
    CHECK_EQ_INT(fish_reels_first(&f, BLOCK_AIR), 0);
    fish_reel(&f, &n);
    CHECK_EQ_INT(fish_reels_first(&f, ITEM_FISHING_ROD), 0);
}

void test_fish(void)
{
    casting();
    nothing_caught();
    catches();
    reel_first();
}
