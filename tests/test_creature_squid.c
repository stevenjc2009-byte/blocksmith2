#include <math.h>
#include <string.h>

#include "block.h"
#include "creature.h"
#include "creature_squid.h"
#include "item.h"
#include "monster.h"
#include "save_creatures.h"
#include "terrain.h"
#include "test.h"
#include "use.h"

/* sq- group: the squid (creature_squid.h): made only in water deep enough
 * to swim, at or under the sea; staying in its water; drying out of it;
 * 10 health; 1 to 3 ink sacs; never more than CREATURE_SQUID_MAX; and
 * saved with the world, old files read as before. */

static World s_w;
static Creatures s_cs, s_b;
static Dropped s_d;
static uint8_t s_buf[SAVE_CREATURES_SIZE(CREATURE_MAX, CREATURE_REGIONS_MAX)];

static void fill(int x0, int y0, int z0, int x1, int y1, int z1, int block)
{
    int x, y, z;

    for (y = y0; y <= y1; y++)
        for (z = z0; z <= z1; z++)
            for (x = x0; x <= x1; x++)
                world_set(&s_w, x, y, z, block);
}

#define LO (SMALL_MIN * CHUNK_SIZE)
#define HI ((SMALL_MIN + SMALL_CHUNKS) * CHUNK_SIZE - 1)

/* The cleared small world as one deep sea: stone at y 40, water 41 to TERRAIN_SEA. */
static void sea_world(uint32_t seed)
{
    test_world_cleared(&s_w);
    s_w.seed = seed;
    fill(LO, 40, LO, HI, 40, HI, BLOCK_STONE);
    fill(LO, 41, LO, HI, TERRAIN_SEA, HI, BLOCK_WATER);
}

/* A seed whose chunk (0, 0) has a squid group. */
static uint32_t group_seed(void)
{
    uint32_t seed;
    int mx, mz;

    for (seed = 1; creature_squid_group(seed, 0, 0, &mx, &mz) == 0; seed++)
        ;
    return seed;
}

static Creature *squid_at(int i, float x, float y, float z, uint32_t rng)
{
    Creature *c = &s_cs.c[i];

    memset(c, 0, sizeof *c);
    c->live = true;
    c->kind = CREATURE_SQUID;
    c->x = x;
    c->y = y;
    c->z = z;
    c->t = -1.0f;
    c->lit_age = CREATURE_LIGHT_REFRESH;
    c->rng = rng;
    return c;
}

static bool wet(float x, float y, float z)
{
    return block_is_water(world_get(&s_w, (int)floorf(x), (int)floorf(y), (int)floorf(z)));
}

static void run(float seconds)
{
    int k, n = (int)(seconds * 30.0f + 0.5f);

    for (k = 0; k < n; k++) {
        creatures_think(&s_cs, &s_w, 1.0f / 30.0f);
        creatures_step(&s_cs, &s_w, 1.0f / 30.0f);
    }
}

static void test_spot(void)
{
    float feet = 0.0f;

    test_world_cleared(&s_w);
    fill(0, 50, 0, 0, 50, 0, BLOCK_STONE); /* (0, 0): deep sea */
    fill(0, 51, 0, 0, TERRAIN_SEA, 0, BLOCK_WATER);
    CHECK_EQ_INT(creature_squid_spot(&s_w, 0, 0, &feet), 1);
    CHECK_NEAR(feet, (float)(TERRAIN_SEA - 1), 0.0001f);
    fill(1, 50, 0, 1, TERRAIN_SEA - 1, 0, BLOCK_STONE); /* (1, 0): one block of water */
    fill(1, TERRAIN_SEA, 0, 1, TERRAIN_SEA, 0, BLOCK_WATER);
    CHECK_EQ_INT(creature_squid_spot(&s_w, 1, 0, &feet), 0);
    fill(2, 50, 0, 2, CREATURE_SQUID_DEPTH + 49, 0, BLOCK_WATER); /* (2, 0): just deep enough */
    CHECK_EQ_INT(creature_squid_spot(&s_w, 2, 0, &feet), 1);
    fill(3, 70, 0, 3, 70, 0, BLOCK_STONE); /* (3, 0): a deep pool over the sea */
    fill(3, 71, 0, 3, 76, 0, BLOCK_WATER);
    CHECK_EQ_INT(creature_squid_spot(&s_w, 3, 0, &feet), 0);
    fill(4, 50, 0, 4, TERRAIN_SEA, 0, BLOCK_STONE); /* (4, 0): land */
    CHECK_EQ_INT(creature_squid_spot(&s_w, 4, 0, &feet), 0);
    fill(5, 50, 0, 5, TERRAIN_SEA - 1, 0, BLOCK_WATER); /* (5, 0): frozen over */
    fill(5, TERRAIN_SEA, 0, 5, TERRAIN_SEA, 0, BLOCK_ICE);
    CHECK_EQ_INT(creature_squid_spot(&s_w, 5, 0, &feet), 1); /* sq-: ice over deep water is no lid (test_squid_extras.c) */
    CHECK_EQ_INT(creature_squid_spot(&s_w, 6, 0, &feet), 0); /* nothing at all */
}

static void test_made(void)
{
    uint32_t seed = group_seed();
    int k, n, made = 0, groups = 0, dry = 0, other = 0, mx, mz;

    sea_world(seed);
    creatures_init(&s_cs);
    CHECK_EQ_INT(creatures_make_chunk(&s_cs, &s_w, 0, 0), 0); /* sq-fix: none as it loads */
    n = creature_squid_make(&s_cs, &s_w, 0, 0); /* as creature_squids_keep() makes them */
    CHECK_EQ_INT(n >= CREATURE_GROUP_MIN && n <= CREATURE_GROUP_MAX, 1);
    for (k = 0; k < CREATURE_MAX; k++) {
        const Creature *c = &s_cs.c[k];

        if (!c->live)
            continue;
        made++;
        other += c->kind != CREATURE_SQUID;
        dry += !wet(c->x, c->y + 0.05f, c->z) || !wet(c->x, c->y + creature_height(c->kind) - 0.05f, c->z);
    }
    CHECK_EQ_INT(made, n);
    CHECK_EQ_INT(other, 0); /* the sea makes no land animals */
    CHECK_EQ_INT(dry, 0);   /* every one wholly in water */

    /* Land, the same seed: none. */
    test_world_cleared(&s_w);
    s_w.seed = seed;
    fill(LO, 10, LO, HI, 10, HI, BLOCK_GRASS);
    creatures_init(&s_cs);
    CHECK_EQ_INT(creature_squid_make(&s_cs, &s_w, 0, 0), 0);
    CHECK_EQ_INT(creature_squids(&s_cs), 0);

    /* About one chunk in CREATURE_SQUID_ONE_IN has a group. */
    for (k = 0; k < 6000; k++)
        groups += creature_squid_group(seed, k % 80 - 40, k / 80 - 40, &mx, &mz) > 0;
    CHECK_EQ_INT(groups > 6000 / CREATURE_SQUID_ONE_IN - 150 && groups < 6000 / CREATURE_SQUID_ONE_IN + 150, 1);
}

/* Squid in a pool on land, open to the air round its top: 120 s of
 * swimming, every frame wholly in the water, never hurt. */
static void test_stays_in_water(void)
{
    float start[8][2], far[8] = { 0 };
    int k, f, out = 0, still = 0, hurt = 0;

    test_world_cleared(&s_w);
    fill(LO, 50, LO, HI, 50, HI, BLOCK_STONE);
    fill(-6, 51, -6, 5, 55, 5, BLOCK_WATER);
    creatures_init(&s_cs);
    for (k = 0; k < 8; k++) {
        squid_at(k, -4.5f + (float)k * 1.2f, 51.5f + (float)(k % 3), -3.5f + (float)(k % 4) * 2.0f,
                 17u + (uint32_t)k * 7919u);
        start[k][0] = s_cs.c[k].x;
        start[k][1] = s_cs.c[k].z;
    }
    for (f = 0; f < 120 * 30; f++) {
        run(1.0f / 30.0f);
        for (k = 0; k < 8; k++) {
            const Creature *c = &s_cs.c[k];
            float dx = c->x - start[k][0], dz = c->z - start[k][1];

            out += !c->live || !wet(c->x, c->y + 0.05f, c->z) || !wet(c->x, c->y + 0.85f, c->z);
            far[k] = sqrtf(dx * dx + dz * dz) > far[k] ? sqrtf(dx * dx + dz * dz) : far[k];
        }
    }
    for (k = 0; k < 8; k++) {
        still += far[k] < 1.5f;
        hurt += s_cs.c[k].harm;
    }
    CHECK_EQ_INT(out, 0);
    CHECK_EQ_INT(still, 0); /* every one swam about */
    CHECK_EQ_INT(hurt, 0);

    /* Drifting still, it floats: no sinking. */
    creatures_init(&s_cs);
    squid_at(0, 0.5f, 52.0f, 0.5f, 5u)->think = 1000.0f;
    run(10.0f);
    CHECK_NEAR(s_cs.c[0].y, 52.0f, 0.01f);
}

/* On land: falls, then CREATURE_SQUID_AIR seconds unhurt, then 2 a second
 * till dead at 10; back in water its air comes back. */
static void test_dries(void)
{
    Creature *c;

    test_world_cleared(&s_w);
    fill(LO, 10, LO, HI, 10, HI, BLOCK_STONE);
    fill(10, 11, 10, 13, 14, 13, BLOCK_WATER);
    creatures_init(&s_cs);
    c = squid_at(0, 0.5f, 14.0f, 0.5f, 3u);
    run(2.0f);
    CHECK_NEAR(c->y, 11.0f, 0.01f); /* out of water it falls */
    run(13.5f); /* 15.5 s */
    CHECK_EQ_INT(c->harm, 0);
    run(0.7f); /* 16.2 s */
    CHECK_EQ_INT(c->harm, CREATURE_SQUID_DRY_DAMAGE);
    CHECK_EQ_INT(c->hurt > 0.0f, 1);
    run(0.3f); /* 16.5 s */
    run(3.0f); /* 19.5 s */
    CHECK_EQ_INT(c->harm, 8);
    CHECK_EQ_INT(c->live, 1);
    run(1.0f); /* 20.5 s */
    CHECK_EQ_INT(c->live, 0);

    c = squid_at(1, 0.5f, 11.0f, 0.5f, 4u);
    run(14.0f);
    c->x = 11.5f; /* into the water before it is hurt */
    c->y = 11.5f;
    c->z = 11.5f;
    run(0.5f);
    CHECK_NEAR(c->dry, 0.0f, 0.0001f);
    c->x = 0.5f; /* out again: the whole air to come */
    c->y = 11.0f;
    c->z = 0.5f;
    run(14.0f);
    CHECK_EQ_INT(c->harm, 0);
    c->x = 11.5f; /* and 60 s in water: never hurt */
    c->y = 11.5f;
    c->z = 11.5f;
    run(60.0f);
    CHECK_EQ_INT(c->harm, 0);
    CHECK_EQ_INT(c->live, 1);
}

static int inked(void)
{
    int k, n = 0;

    for (k = 0; k < DROPPED_MAX; k++)
        if (s_d.d[k].live && s_d.d[k].id == ITEM_INK_SAC)
            n += s_d.d[k].count;
    return n;
}

static void test_health_and_ink(void)
{
    GameRules r;
    Hotbar hb;
    int seen[CREATURE_MEAT_MAX + 2] = { 0 }, bad = 0, hits = 0, got = CREATURE_HIT_HURT, k;
    Creature *c;

    CHECK_EQ_INT(creature_health(CREATURE_SQUID), 10);
    CHECK_EQ_INT(creature_meat(CREATURE_SQUID), ITEM_INK_SAC);
    CHECK_EQ_INT((int)ITEM_INK_SAC != (int)BLOCK_AIR, 1);
    CHECK_EQ_INT(creature_extra(CREATURE_SQUID), BLOCK_AIR);
    CHECK_EQ_INT(monster_is(CREATURE_SQUID), 0);
    creatures_init(&s_cs);
    c = squid_at(0, 0.0f, 0.0f, 0.0f, 9u);
    while (got == CREATURE_HIT_HURT && hits < 100) {
        c->hurt = 0.0f;
        got = creature_hit(&s_cs, 0, creature_damage(BLOCK_AIR), 1.0f, 0.0f);
        hits++;
    }
    CHECK_EQ_INT(got, CREATURE_HIT_KILLED);
    CHECK_EQ_INT(hits, 10 / CREATURE_HAND_DAMAGE);

    /* Killed in survival: 1 to 3 ink sacs, each count coming up. */
    gamerules_new(&r);
    memset(&hb, 0, sizeof hb);
    for (k = 0; k < 300; k++) {
        int n, h;

        creatures_init(&s_cs);
        dropped_init(&s_d);
        c = squid_at(2, 0.0f, 10.0f, 0.0f, (uint32_t)k * 2654435761u);
        for (h = 0, got = CREATURE_HIT_NONE; h < 10 && got != CREATURE_HIT_KILLED; h++) {
            c->hurt = 0.0f;
            got = use_hit(&s_d, &s_cs, &hb, &r, 2, 1.0f, 0.0f);
        }
        n = inked();
        bad += got != CREATURE_HIT_KILLED || n < 1 || n > CREATURE_MEAT_MAX;
        if (n >= 1 && n <= CREATURE_MEAT_MAX)
            seen[n]++;
    }
    CHECK_EQ_INT(bad, 0);
    for (k = 1; k <= CREATURE_MEAT_MAX; k++)
        CHECK_EQ_INT(seen[k] > 30, 1);
}

static void test_cap(void)
{
    int k, n;

    sea_world(group_seed());
    creatures_init(&s_cs);
    for (k = 0; k < CREATURE_SQUID_MAX; k++) /* all far off, in land not loaded */
        squid_at(k, 10000.0f + (float)k, 50.0f, 10000.0f, 1u);
    n = creature_squid_make(&s_cs, &s_w, 0, 0);
    CHECK_EQ_INT(n > 0, 1); /* far ones make room */
    CHECK_EQ_INT(creature_squids(&s_cs), CREATURE_SQUID_MAX);
    for (k = 0; k < CREATURE_MAX; k++) /* now all here, in loaded land */
        if (s_cs.c[k].live) {
            s_cs.c[k].x = 0.5f;
            s_cs.c[k].z = 0.5f;
        }
    creatures_init(&s_b);
    memcpy(&s_b, &s_cs, sizeof s_b);
    CHECK_EQ_INT(creature_squid_make(&s_cs, &s_w, 0, 0), 0);
    CHECK_EQ_INT(creature_squids(&s_cs), CREATURE_SQUID_MAX);
    CHECK_EQ_INT(memcmp(&s_b, &s_cs, sizeof s_b), 0); /* none moved */
}

static void test_saved(void)
{
    size_t n;
    int k, found = -1;

    creatures_init(&s_cs);
    s_cs.c[0].live = true; /* a pig, as an old file holds */
    s_cs.c[0].kind = CREATURE_PIG;
    s_cs.c[0].x = 3.25f;
    s_cs.c[0].y = 64.0f;
    n = save_creatures_pack(&s_cs, s_buf);
    CHECK_EQ_INT((int)n, (int)SAVE_CREATURES_SIZE(1, 0));
    CHECK_EQ_INT(s_buf[12], CREATURE_PIG); /* the pig's kind byte as before */
    CHECK_EQ_INT(save_creatures_unpack(s_buf, (long)n, &s_b), 1);
    CHECK_EQ_INT(s_b.c[0].kind, CREATURE_PIG);

    squid_at(9, -40.5f, 55.25f, 1234.5f, 0xC0FFEEu);
    s_cs.c[9].yaw = 1.5f;
    s_cs.c[9].aim = -2.0f;
    s_cs.c[9].think = 3.0f;
    s_cs.c[9].walking = true;
    n = save_creatures_pack(&s_cs, s_buf);
    CHECK_EQ_INT((int)n, (int)SAVE_CREATURES_SIZE(2, 0));
    CHECK_EQ_INT(save_creatures_unpack(s_buf, (long)n, &s_b), 1);
    for (k = 0; k < CREATURE_MAX; k++)
        if (s_b.c[k].live && s_b.c[k].kind == CREATURE_SQUID)
            found = k;
    CHECK_EQ_INT(found >= 0, 1);
    if (found < 0)
        return;
    CHECK_EQ_INT(creatures_live(&s_b), 2);
    CHECK_NEAR(s_b.c[found].x, -40.5f, 0.0001f);
    CHECK_NEAR(s_b.c[found].y, 55.25f, 0.0001f);
    CHECK_NEAR(s_b.c[found].z, 1234.5f, 0.0001f);
    CHECK_NEAR(s_b.c[found].yaw, 1.5f, 0.0001f);
    CHECK_EQ_INT((int)s_b.c[found].rng, (int)0xC0FFEEu);
    CHECK_EQ_INT(s_b.c[found].walking, 1);
}

void test_creature_squid(void)
{
    test_spot();
    test_made();
    test_stays_in_water();
    test_dries();
    test_health_and_ink();
    test_cap();
    test_saved();
}
