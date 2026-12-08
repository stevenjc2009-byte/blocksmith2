#include <math.h>
#include <string.h>

#include "block.h"
#include "creature.h"
#include "dim.h"
#include "light.h"
#include "test.h"

/* Row 6-01: animals made with the land (creature.c, creature_spawn.c):
 * which chunks get a group, standing only on grass, made once per chunk,
 * room for a new one, frozen while their chunk is not loaded, falling,
 * landing, walls, ceilings, pushed up out of a block, and torch light. */

static World s_w;
static Creatures s_cs;

/* The first seed from 1 up whose chunk (cx, cz) has a group. */
static uint32_t seed_with_group(int cx, int cz)
{
    uint32_t seed;
    int kind, mx, mz;

    for (seed = 1u; creature_group(seed, cx, cz, &kind, &mx, &mz) == 0; seed++)
        ;
    return seed;
}

/* The cleared small world of seed `seed`, block at y 10 under every
 * loaded column. */
static void floor_world(uint32_t seed, int block)
{
    int x, z;

    test_world_cleared(&s_w);
    s_w.seed = seed;
    for (z = SMALL_MIN * CHUNK_SIZE; z < (SMALL_MIN + SMALL_CHUNKS) * CHUNK_SIZE; z++)
        for (x = SMALL_MIN * CHUNK_SIZE; x < (SMALL_MIN + SMALL_CHUNKS) * CHUNK_SIZE; x++)
            world_set(&s_w, x, 10, z, block);
}

/* One pig, put there by hand, standing still. */
static Creature *pig_at(float x, float y, float z)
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
    return c;
}

static void run(float seconds)
{
    int k, n = (int)(seconds * 30.0f + 0.5f);

    for (k = 0; k < n; k++)
        creatures_step(&s_cs, &s_w, 1.0f / 30.0f);
}

static void test_group_rule(void)
{
    int cx, cz, kind, mx, mz, kind2, mx2, mz2, groups = 0, differ = 0, bad = 0, sizes[8] = { 0 };

    for (cz = -32; cz < 32; cz++)
        for (cx = -32; cx < 32; cx++) {
            int n = creature_group(2026u, cx, cz, &kind, &mx, &mz);
            int n2 = creature_group(2026u, cx, cz, &kind2, &mx2, &mz2);

            differ += (n > 0) != (creature_group(2027u, cx, cz, &kind2, &mx2, &mz2) > 0);
            if (n == 0)
                continue;
            groups++;
            sizes[n < 8 ? n : 7]++;
            bad += n < CREATURE_GROUP_MIN || n > CREATURE_GROUP_MAX;
            bad += kind < 0 || kind >= CREATURE_ANIMALS; /* never a monster (row 6-02) */
            bad += mx - cx * CHUNK_SIZE < 4 || mx - cx * CHUNK_SIZE > 11;
            bad += mz - cz * CHUNK_SIZE < 4 || mz - cz * CHUNK_SIZE > 11;
            /* The same seed and chunk: the same group every time. */
            creature_group(2026u, cx, cz, &kind2, &mx2, &mz2);
            bad += n2 != n || kind2 != kind || mx2 != mx || mz2 != mz;
        }
    CHECK_EQ_INT(bad, 0);
    /* One chunk in CREATURE_GROUP_ONE_IN, give or take a quarter. */
    CHECK_EQ_INT(groups * CREATURE_GROUP_ONE_IN * 4 > 4096 * 3, 1);
    CHECK_EQ_INT(groups * CREATURE_GROUP_ONE_IN * 4 < 4096 * 5, 1);
    CHECK_EQ_INT(sizes[2] > 0 && sizes[3] > 0 && sizes[4] > 0, 1);
    CHECK_EQ_INT(differ > 100, 1); /* another seed, other chunks */
}

static void test_on_grass(void)
{
    uint32_t seed = seed_with_group(0, 0);
    int kind, mx, mz, n = creature_group(seed, 0, 0, &kind, &mx, &mz), made, k, j, bad = 0;

    floor_world(seed, BLOCK_GRASS);
    world_set(&s_w, 2, 11, 2, BLOCK_SHORT_GRASS); /* a plant on it does not matter */
    creatures_init(&s_cs);
    made = creatures_make_chunk(&s_cs, &s_w, 0, 0);
    CHECK_EQ_INT(made >= 1 && made <= n, 1);
    CHECK_EQ_INT(creatures_live(&s_cs), made);
    for (k = 0; k < CREATURE_MAX; k++) {
        const Creature *c = &s_cs.c[k];
        int x = (int)floorf(c->x), z = (int)floorf(c->z);

        if (!c->live)
            continue;
        bad += c->kind != kind;
        bad += fabsf(c->y - 11.0f) > 1e-6f; /* feet on the grass */
        bad += fabsf(c->x - (float)x - 0.5f) > 1e-6f || fabsf(c->z - (float)z - 0.5f) > 1e-6f;
        bad += world_get(&s_w, x, 10, z) != BLOCK_GRASS;
        bad += x < 0 || x >= CHUNK_SIZE || z < 0 || z >= CHUNK_SIZE;
        bad += x - mx > CREATURE_GROUP_SPREAD || mx - x > CREATURE_GROUP_SPREAD;
        bad += z - mz > CREATURE_GROUP_SPREAD || mz - z > CREATURE_GROUP_SPREAD;
        bad += c->think > 0.0f || c->walking || c->aim != c->yaw; /* standing, chooses at once */
        for (j = 0; j < k; j++) { /* never two on one column, nor with the same numbers */
            bad += s_cs.c[j].live && floorf(s_cs.c[j].x) == floorf(c->x) &&
                   floorf(s_cs.c[j].z) == floorf(c->z);
            bad += s_cs.c[j].live && s_cs.c[j].rng == c->rng;
        }
    }
    CHECK_EQ_INT(bad, 0);

    /* Nothing on sand, under water, under a tree's leaves, or on snow. */
    floor_world(seed, BLOCK_SAND);
    creatures_init(&s_cs);
    CHECK_EQ_INT(creatures_make_chunk(&s_cs, &s_w, 0, 0), 0);
    floor_world(seed, BLOCK_SNOWY_GRASS);
    creatures_init(&s_cs);
    CHECK_EQ_INT(creatures_make_chunk(&s_cs, &s_w, 0, 0), 0);
    floor_world(seed, BLOCK_GRASS); /* DIM-5/14: nor on grass in the Glasswild */
    s_w.dim = DIM_GLASS;
    creatures_init(&s_cs);
    CHECK_EQ_INT(creatures_make_chunk(&s_cs, &s_w, 0, 0), 0);
    s_w.dim = DIM_HOME;
    floor_world(seed, BLOCK_GRASS);
    for (k = 0; k < CHUNK_SIZE * CHUNK_SIZE; k++)
        world_set(&s_w, k % CHUNK_SIZE, 11, k / CHUNK_SIZE, BLOCK_WATER);
    creatures_init(&s_cs);
    CHECK_EQ_INT(creatures_make_chunk(&s_cs, &s_w, 0, 0), 0);
    floor_world(seed, BLOCK_GRASS);
    for (k = 0; k < CHUNK_SIZE * CHUNK_SIZE; k++)
        world_set(&s_w, k % CHUNK_SIZE, 14, k / CHUNK_SIZE, BLOCK_OAK_LEAVES);
    creatures_init(&s_cs);
    CHECK_EQ_INT(creatures_make_chunk(&s_cs, &s_w, 0, 0), 0);
    CHECK_EQ_INT(creatures_made(&s_cs, 0, 0), 1); /* tried once: never again */
}

static void test_made_once(void)
{
    uint32_t seed = seed_with_group(0, 0);
    int cx, cz, made, live, missing = 0;

    floor_world(seed, BLOCK_GRASS);
    creatures_init(&s_cs);
    made = creatures_watch(&s_cs, &s_w);
    CHECK_EQ_INT(made > 0, 1);
    for (cz = SMALL_MIN; cz < SMALL_MIN + SMALL_CHUNKS; cz++)
        for (cx = SMALL_MIN; cx < SMALL_MIN + SMALL_CHUNKS; cx++)
            missing += !creatures_made(&s_cs, cx, cz);
    CHECK_EQ_INT(missing, 0);
    CHECK_EQ_INT(creatures_made(&s_cs, 5, 5), 0); /* not loaded */
    CHECK_EQ_INT(creatures_watch(&s_cs, &s_w), 0);
    CHECK_EQ_INT(creatures_make_chunk(&s_cs, &s_w, 0, 0), 0);

    /* Put away and loaded again: none made, none lost. */
    live = creatures_live(&s_cs);
    world_unload(&s_w, 0, 0);
    CHECK_EQ_INT(creatures_watch(&s_cs, &s_w), 0);
    world_load(&s_w, 0, 0);
    CHECK_EQ_INT(creatures_watch(&s_cs, &s_w), 0);
    CHECK_EQ_INT(creatures_live(&s_cs), live);

    /* A chunk not loaded is left to make its own later. */
    CHECK_EQ_INT(creatures_make_chunk(&s_cs, &s_w, 40, 40), 0);
    CHECK_EQ_INT(creatures_made(&s_cs, 40, 40), 0);

    /* Each chunk remembered on its own, either side of the squares' edges. */
    floor_world(seed, BLOCK_GRASS);
    creatures_init(&s_cs);
    creatures_make_chunk(&s_cs, &s_w, 0, 0);
    creatures_make_chunk(&s_cs, &s_w, -1, -2);
    CHECK_EQ_INT(creatures_made(&s_cs, 0, 0) && creatures_made(&s_cs, -1, -2), 1);
    CHECK_EQ_INT(creatures_made(&s_cs, 1, 0) || creatures_made(&s_cs, 0, 1) ||
                 creatures_made(&s_cs, -1, 0) || creatures_made(&s_cs, 0, -2) ||
                 creatures_made(&s_cs, CREATURE_REGION, 0) || creatures_made(&s_cs, 0, -CREATURE_REGION) ||
                 creatures_made(&s_cs, -1 - CREATURE_REGION, -2) || creatures_made(&s_cs, -1, -2 + CREATURE_REGION),
                 0);
}

static void test_room(void)
{
    uint32_t seed = seed_with_group(0, 0);
    int k, made, moved = 0, near = 0;

    /* Full, all far away in chunks not loaded: the farthest make room. */
    floor_world(seed, BLOCK_GRASS);
    creatures_init(&s_cs);
    for (k = 0; k < CREATURE_MAX; k++) {
        s_cs.c[k].live = true;
        s_cs.c[k].x = 1000.5f + (float)k;
        s_cs.c[k].y = 50.0f;
        s_cs.c[k].z = 0.5f;
    }
    made = creatures_make_chunk(&s_cs, &s_w, 0, 0);
    CHECK_EQ_INT(made > 0, 1);
    CHECK_EQ_INT(creatures_live(&s_cs), CREATURE_MAX);
    for (k = 0; k < CREATURE_MAX; k++) {
        near += s_cs.c[k].x < 100.0f;
        moved += s_cs.c[k].x < 100.0f && k >= CREATURE_MAX - made;
    }
    CHECK_EQ_INT(near, made);
    CHECK_EQ_INT(moved, made);

    /* Full, all in loaded chunks: none made, none lost. */
    creatures_init(&s_cs);
    for (k = 0; k < CREATURE_MAX; k++) {
        s_cs.c[k].live = true;
        s_cs.c[k].x = 20.5f;
        s_cs.c[k].y = 11.0f;
        s_cs.c[k].z = 20.5f;
    }
    CHECK_EQ_INT(creatures_make_chunk(&s_cs, &s_w, 0, 0), 0);
    CHECK_EQ_INT(creatures_live(&s_cs), CREATURE_MAX);

    /* Every square in use: a chunk of a new one counts as made. */
    creatures_init(&s_cs);
    for (k = 0; k < CREATURE_REGIONS_MAX; k++) {
        s_cs.region[k].rx = 1000 + k;
        s_cs.region[k].rz = 1000;
    }
    s_cs.regions = CREATURE_REGIONS_MAX;
    CHECK_EQ_INT(creatures_made(&s_cs, 0, 0), 1);
    CHECK_EQ_INT(creatures_make_chunk(&s_cs, &s_w, 0, 0), 0);
    CHECK_EQ_INT(creatures_made(&s_cs, 1000 * CREATURE_REGION, 1000 * CREATURE_REGION), 0);
}

static void test_fall(void)
{
    Creature *c;
    int y, z;

    floor_world(0u, BLOCK_STONE);
    world_set(&s_w, 0, 20, 0, BLOCK_STONE);
    c = pig_at(0.5f, 21.0f, 0.5f);
    run(0.5f);
    CHECK_NEAR(c->y, 21.0f, 1e-5); /* stands on its block */
    world_set(&s_w, 0, 20, 0, BLOCK_AIR);
    run(2.0f);
    CHECK_NEAR(c->y, 11.0f, 1e-5); /* fell and landed on the floor */
    CHECK_NEAR(c->vy, 0.0f, 1e-6);

    /* Fast: never through the floor. */
    c->y = 30.0f;
    c->vy = -CREATURE_FALL_MAX;
    run(1.0f);
    CHECK_NEAR(c->y, 11.0f, 1e-5);

    /* Half over a block: held up by it (a pig is wider than a gap). */
    world_set(&s_w, 1, 20, 0, BLOCK_STONE);
    c = pig_at(1.0f, 21.0f, 0.5f);
    run(1.0f);
    CHECK_NEAR(c->y, 21.0f, 1e-5);

    /* A wall stops it; a ceiling stops it going up. */
    for (z = -3; z <= 3; z++)
        for (y = 11; y <= 12; y++)
            world_set(&s_w, 3, y, z, BLOCK_STONE);
    c = pig_at(0.5f, 11.0f, 0.5f);
    c->vx = 3.0f;
    run(2.0f);
    CHECK_EQ_INT(c->x > 1.5f && c->x + creature_half(CREATURE_PIG) <= 3.0f + 1e-4f, 1);
    world_set(&s_w, 0, 12, -2, BLOCK_STONE);
    c = pig_at(0.5f, 11.0f, -1.5f);
    c->vy = 10.0f;
    run(0.5f);
    CHECK_NEAR(c->y, 11.0f, 1e-5);

    /* A block put where it stands: up on top of it. */
    c = pig_at(-1.5f, 11.0f, 0.5f);
    world_set(&s_w, -2, 11, 0, BLOCK_STONE);
    run(0.1f);
    CHECK_NEAR(c->y, 12.0f, 1e-5);

    /* In a chunk not loaded: frozen in the air. */
    c = pig_at(200.5f, 50.0f, 200.5f);
    run(1.0f);
    CHECK_NEAR(c->y, 50.0f, 1e-6);
}

static void test_creature_light(void)
{
    Creature *c;
    int k, lit = 0;

    floor_world(0u, BLOCK_STONE);
    world_set(&s_w, 0, 11, 0, BLOCK_TORCH);
    c = pig_at(2.5f, 11.0f, 0.5f);
    run(0.1f);
    CHECK_EQ_INT(c->t > 0.0f, 1);
    CHECK_NEAR(c->t, light_brightness(light_world_level(&s_w, 2, 11, 0)), 1e-6);
    c = pig_at(25.5f, 11.0f, 25.5f);
    run(0.1f);
    CHECK_NEAR(c->t, 0.0f, 1e-6); /* far from the torch: none */
    /* Overnight 11-30: under a wide roof, the sky's light is dimmer. */
    for (k = 20; k <= 31; k++) {
        int x;

        for (x = 20; x <= 31; x++)
            world_set(&s_w, x, 14, k, BLOCK_STONE);
    }
    c = pig_at(25.5f, 11.0f, 25.5f);
    run(0.1f);
    CHECK_NEAR(c->t, light_world_t(&s_w, 25, 11, 25), 1e-6);
    CHECK_EQ_INT(light_t_sky(c->t) < 0.5f, 1);

    /* At most CREATURE_LIGHTS_A_STEP in one step; the rest in the next. */
    creatures_init(&s_cs);
    for (k = 0; k < 10; k++) {
        s_cs.c[k].live = true;
        s_cs.c[k].x = (float)k + 0.5f;
        s_cs.c[k].y = 11.0f;
        s_cs.c[k].z = 3.5f;
        s_cs.c[k].t = -1.0f;
        s_cs.c[k].lit_age = CREATURE_LIGHT_REFRESH;
    }
    creatures_step(&s_cs, &s_w, 1.0f / 30.0f);
    for (k = 0; k < 10; k++)
        lit += s_cs.c[k].t >= 0.0f;
    CHECK_EQ_INT(lit, CREATURE_LIGHTS_A_STEP);
    creatures_step(&s_cs, &s_w, 1.0f / 30.0f);
    creatures_step(&s_cs, &s_w, 1.0f / 30.0f);
    for (lit = 0, k = 0; k < 10; k++)
        lit += s_cs.c[k].t >= 0.0f;
    CHECK_EQ_INT(lit, 10);
}

/* Row 6-01h: a chicken flaps down no faster than CREATURE_CHICKEN_FALL_MAX
 * and still lands; the others fall at the full speed. */
static void test_chicken_fall(void)
{
    Creature *c;

    CHECK_NEAR(creature_fall_max(CREATURE_CHICKEN), CREATURE_CHICKEN_FALL_MAX, 1e-6);
    CHECK_NEAR(creature_fall_max(CREATURE_PIG), CREATURE_FALL_MAX, 1e-6);
    CHECK_NEAR(creature_fall_max(CREATURE_SHEEP), CREATURE_FALL_MAX, 1e-6);
    floor_world(0u, BLOCK_STONE);
    c = pig_at(0.5f, 21.0f, 0.5f);
    c->kind = CREATURE_CHICKEN;
    run(1.0f);
    CHECK_EQ_INT(c->y < 20.0f && c->y > 21.0f - CREATURE_CHICKEN_FALL_MAX - 0.05f, 1); /* slowly */
    CHECK_EQ_INT(c->vy >= -CREATURE_CHICKEN_FALL_MAX - 1e-5f, 1);
    run(5.0f);
    CHECK_NEAR(c->y, 11.0f, 1e-5); /* landed */
    c = pig_at(0.5f, 21.0f, 0.5f); /* a pig the same second falls far */
    run(1.0f);
    CHECK_NEAR(c->y, 11.0f, 1e-5);
}

void test_creature(void)
{
    test_group_rule();
    test_on_grass();
    test_made_once();
    test_room();
    test_fall();
    test_chicken_fall();
    test_creature_light();
}
