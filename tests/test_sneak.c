#include <math.h>
#include <stdbool.h>

#include "block.h"
#include "player.h"
#include "sneak.h"
#include "test.h"
#include "world.h"

/* Row 5-11: sneaking. The eye 0.35 lower; the walk at 0.3 of the speed;
 * standing on the ground, never off an edge, along x, along z or both
 * together (the inside corner of an L), a one-block drop as much as a
 * cliff; leaning out until the body's edge is at the drop; sliding along
 * an edge; stepping back from one; in water or the air only slower. */

#define L 64           /* the height the scenes stand at */
#define DT (1.0f / 30.0f)
#define WALK 4.3f      /* walking speed, blocks a second */
#define SLOW (WALK * SNEAK_SCALE)

static World s_w;

/* Stone at height y over cells x0..x1, z0..z1. */
static void slab(int x0, int x1, int z0, int z1, int y)
{
    int x, z;

    for (z = z0; z <= z1; z++)
        for (x = x0; x <= x1; x++)
            world_set(&s_w, x, y, z, BLOCK_STONE);
}

/* A cleared world with one stone floor, cells x0..x1, z0..z1, under L. */
static void floor_only(int x0, int x1, int z0, int z1)
{
    test_world_cleared(&s_w);
    slab(x0, x1, z0, z1, L - 1);
}

/* Push the Circle Pad (vx, vz) for n frames, sneaking or not. */
static void walk(Player *p, bool on, float vx, float vz, int n)
{
    int i;

    for (i = 0; i < n; i++) {
        float wx = vx, wz = vz;

        sneak_walk(on, p, &s_w, DT, &wx, &wz);
        player_step(p, &s_w, wx, wz, DT);
    }
}

/* What sneak_walk makes of (vx, vz) for p, for a step of dt. */
static void once(const Player *p, bool on, float dt, float vx, float vz, float *ox, float *oz)
{
    *ox = vx;
    *oz = vz;
    sneak_walk(on, p, &s_w, dt, ox, oz);
}

static void test_eye_and_speed(void)
{
    Player p = { 2.5f, (float)L, 2.5f, 0.0f, true };
    float vx, vz;

    CHECK_NEAR(sneak_eye(false), 1.62, 1e-6);
    CHECK_NEAR(sneak_eye(true), 1.27, 1e-6);
    floor_only(0, 4, 0, 4);
    /* Off: as it was, even pushing off an edge. */
    p.x = 5.25f;
    once(&p, false, DT, WALK, -1.0f, &vx, &vz);
    CHECK_NEAR(vx, WALK, 0.0);
    CHECK_NEAR(vz, -1.0, 0.0);
    /* On, in the middle of the floor: 0.3 of the speed, nothing cut. */
    p.x = 2.5f;
    once(&p, true, DT, WALK, 0.0f, &vx, &vz);
    CHECK_NEAR(vx, 1.29, 1e-5);
    CHECK_NEAR(vz, 0.0, 0.0);
    once(&p, true, DT, 3.0f, -2.0f, &vx, &vz);
    CHECK_NEAR(vx, 0.9, 1e-5);
    CHECK_NEAR(vz, -0.6, 1e-5);
    /* Stepping back from the edge is not cut. */
    p.x = 5.25f;
    once(&p, true, DT, -WALK, 0.0f, &vx, &vz);
    CHECK_NEAR(vx, -1.29, 1e-5);
    /* At the very edge, pushing out: nothing. */
    p.x = 5.29f;
    once(&p, true, DT, WALK, 0.0f, &vx, &vz);
    CHECK_NEAR(vx, 0.0, 0.0);
    /* A long step from 5.0 would end at 5.3225, off: it is cut back 0.05
     * once, to 5.2725, still over the floor: 0.2725 in a quarter second. */
    p.x = 5.0f;
    once(&p, true, 0.25f, WALK, 0.0f, &vx, &vz);
    CHECK_NEAR(vx, 1.09, 1e-4);
    /* The same off the -x side, and along z both ways. */
    p.x = 0.0f;
    once(&p, true, 0.25f, -WALK, 0.0f, &vx, &vz);
    CHECK_NEAR(vx, -1.09, 1e-4);
    p.x = 2.5f;
    p.z = 0.0f;
    once(&p, true, 0.25f, 0.0f, -WALK, &vx, &vz);
    CHECK_NEAR(vz, -1.09, 1e-4);
    p.z = 5.0f;
    once(&p, true, 0.25f, 0.0f, WALK, &vx, &vz);
    CHECK_NEAR(vz, 1.09, 1e-4);
    /* No time, or no number: only slower, and it comes back. */
    once(&p, true, 0.0f, WALK, 0.0f, &vx, &vz);
    CHECK_NEAR(vx, 1.29, 1e-5);
    once(&p, true, DT, NAN, 0.0f, &vx, &vz);
    CHECK_EQ_INT(isnan(vx) != 0, 1);
}

/* Walking 3 s at an edge of the 5 x 5 floor, by (dx, dz): sneaking it
 * stops with the body's edge at the drop and stays up; not, it falls. */
static void test_edges(void)
{
    static const int k_dir[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
    int k;

    for (k = 0; k < 4; k++) {
        Player p = { 2.5f, (float)L, 2.5f, 0.0f, true };
        float vx = WALK * (float)k_dir[k][0], vz = WALK * (float)k_dir[k][1];
        float stop = k_dir[k][0] + k_dir[k][1] > 0 ? 5.3f : -0.3f;
        float along;

        floor_only(0, 4, 0, 4);
        walk(&p, true, vx, vz, 90);
        along = k_dir[k][0] != 0 ? p.x : p.z;
        CHECK_NEAR(p.y, L, 1e-4);
        CHECK_EQ_INT(p.on_ground, 1);
        CHECK_NEAR(along, stop - 0.05f * (float)(k_dir[k][0] + k_dir[k][1]), 0.05);
        CHECK_NEAR(k_dir[k][0] != 0 ? p.z : p.x, 2.5, 1e-4);
        p.x = 2.5f;
        p.z = 2.5f;
        walk(&p, false, vx, vz, 90);
        CHECK_EQ_INT(p.y < L - 1, 1);
    }
}

/* A one-block step down is an edge as much as a cliff is; a one-block
 * step up is hopped as when walking, and its far edge holds again. */
static void test_steps(void)
{
    Player p = { 2.5f, (float)L, 2.5f, 0.0f, true };

    floor_only(0, 4, 0, 4);
    slab(5, 9, 0, 4, L - 2); /* lower by one */
    walk(&p, true, WALK, 0.0f, 120);
    CHECK_NEAR(p.y, L, 1e-4);
    CHECK_NEAR(p.x, 5.25, 0.05);

    p.x = 2.5f;
    floor_only(0, 9, 0, 4);
    slab(5, 9, 0, 4, L); /* higher by one */
    walk(&p, true, WALK, 0.0f, 240);
    CHECK_NEAR(p.y, L + 1, 1e-4);
    CHECK_NEAR(p.x, 10.25, 0.05);
}

/* Into the inside corner of an L of floor (cells x 0..4 at z 0..1, and
 * x 0..1 at z 0..4): each way alone stays over the floor, but both
 * together would leave it, so both are cut. */
static void test_inside_corner(void)
{
    Player p = { 1.0f, (float)L, 1.0f, 0.0f, true };
    float d = WALK * 0.70710678f;

    floor_only(0, 4, 0, 1);
    slab(0, 1, 2, 4, L - 1);
    walk(&p, true, d, d, 90);
    CHECK_NEAR(p.y, L, 1e-4);
    CHECK_NEAR(p.x, 2.25, 0.05);
    CHECK_NEAR(p.z, 2.25, 0.05);
    CHECK_NEAR(p.x, p.z, 1e-4);
}

/* Off the far corner of the floor: x and z both stop at the drop. Along
 * an edge at a slant: x stops, z keeps its whole speed. */
static void test_corner_and_slide(void)
{
    Player p = { 2.5f, (float)L, 2.5f, 0.0f, true };
    float d = WALK * 0.70710678f;

    floor_only(0, 4, 0, 4);
    walk(&p, true, d, d, 120);
    CHECK_NEAR(p.y, L, 1e-4);
    CHECK_NEAR(p.x, 5.25, 0.05);
    CHECK_NEAR(p.z, 5.25, 0.05);

    floor_only(0, 4, -20, 4);
    p.x = 4.5f;
    p.z = -10.5f;
    walk(&p, true, WALK * 0.5f, WALK * 0.8660254f, 90);
    CHECK_NEAR(p.y, L, 1e-4);
    CHECK_NEAR(p.x, 5.25, 0.05);
    CHECK_NEAR(p.z, -10.5 + SLOW * 0.8660254 * 3.0, 0.01);
}

/* In water, or off the ground, the walk is only slower: no edge holds. */
static void test_wet_and_air(void)
{
    Player p = { 5.29f, (float)L, 2.5f, 0.0f, true };
    float vx, vz;

    floor_only(0, 4, 0, 4);
    once(&p, true, DT, WALK, 0.0f, &vx, &vz);
    CHECK_NEAR(vx, 0.0, 0.0); /* on the ground at the edge: held */
    world_set(&s_w, 5, L, 2, BLOCK_WATER);
    world_set(&s_w, 4, L, 2, BLOCK_WATER);
    once(&p, true, DT, WALK, 0.0f, &vx, &vz);
    CHECK_NEAR(vx, 1.29, 1e-5);
    floor_only(0, 4, 0, 4);
    p.on_ground = false;
    once(&p, true, DT, WALK, 0.0f, &vx, &vz);
    CHECK_NEAR(vx, 1.29, 1e-5);
}

void test_sneak(void)
{
    test_eye_and_speed();
    test_edges();
    test_steps();
    test_inside_corner();
    test_corner_and_slide();
    test_wet_and_air();
}
