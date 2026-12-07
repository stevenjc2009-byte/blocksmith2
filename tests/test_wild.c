#include <math.h>
#include <string.h>

#include "biome.h"
#include "block.h"
#include "box.h"
#include "creature.h"
#include "creature_mesh.h"
#include "creature_squid.h"
#include "dropped.h"
#include "item.h"
#include "item_more.h"
#include "loot.h"
#include "save_creatures.h"
#include "save_internal.h"
#include "terrain.h"
#include "test.h"
#include "test_wild.h"
#include "test_world1.h"
#include "use.h"
#include "wild.h"
#include "world_coords.h"

/* WORLD-5: horses, rabbits and fish (wild.h): their kinds and drops, where
 * their groups come, a horse saddled (riding, getting off, saving and a
 * rabbit's hop: test_wild_ride.c); fish made in deep water, floating, and
 * let go far off; their models; the dungeon's saddle. */

World test_wild_w;
Creatures test_wild_cs;
static Dropped s_d;
static MeshVertex s_v[CREATURE_VERTS_MAX];

static const GameRules SURV = { GAMEMODE_SURVIVAL, DEATH_NORMAL };

void wild_floor(int block, int biome)
{
    int x, z;

    test_world_cleared(&s_w);
    for (z = -32; z < 32; z++)
        for (x = -32; x < 32; x++) {
            world_set(&s_w, x, L, z, block);
            test_slot_chunk(&s_w, block_to_chunk(x), block_to_chunk(z))->biome[z & 15][x & 15] = (uint8_t)biome;
        }
    creatures_init(&s_cs);
}

Creature *wild_put(int i, int kind, float x, float y, float z)
{
    Creature *c = &s_cs.c[i];

    memset(c, 0, sizeof *c);
    c->live = true;
    c->kind = kind;
    c->x = x;
    c->y = y;
    c->z = z;
    c->think = 1.0f; /* deciding soon */
    return c;
}

static int live_of(int kind)
{
    int k, n = 0;

    for (k = 0; k < CREATURE_MAX; k++)
        n += s_cs.c[k].live && s_cs.c[k].kind == kind;
    return n;
}

static void wild_t_kinds(void)
{
    int k;

    for (k = CREATURE_HORSE; k <= CREATURE_FISH; k++) {
        CHECK_EQ_INT(creature_animal(k), 1); /* saved, never a monster */
        CHECK_EQ_INT(creature_half(k) > 0.0f && creature_height(k) > 0.0f, 1);
    }
    CHECK_EQ_INT(CREATURE_FISH + 1, CREATURE_KINDS); /* after the brute: no saved kind moved */
    CHECK_EQ_INT(CREATURE_HORSE, CREATURE_BRUTE + 1);
    CHECK_EQ_INT(creature_swims(CREATURE_FISH) && creature_swims(CREATURE_SQUID), 1);
    CHECK_EQ_INT(creature_swims(CREATURE_HORSE) || creature_swims(CREATURE_RABBIT), 0);
    CHECK_EQ_INT(creature_health(CREATURE_HORSE), WILD_HORSE_HEALTH);
    CHECK_EQ_INT(creature_health(CREATURE_RABBIT), WILD_RABBIT_HEALTH);
    CHECK_EQ_INT(creature_health(CREATURE_FISH), WILD_FISH_HEALTH);
    CHECK_EQ_INT(creature_meat(CREATURE_HORSE), ITEM_LEATHER);
    CHECK_EQ_INT(creature_meat(CREATURE_RABBIT), ITEM_RAW_RABBIT);
    CHECK_EQ_INT(creature_meat(CREATURE_FISH), ITEM_RAW_FISH);
    CHECK_EQ_INT(item_count_max(ITEM_SADDLE), 1);
    CHECK_EQ_INT(item_food(ITEM_RAW_RABBIT), ITEM_RAW_RABBIT_FOOD);
    CHECK_EQ_INT(item_food(ITEM_COOKED_RABBIT), ITEM_COOKED_RABBIT_FOOD);
    CHECK_EQ_INT(item_more_cook(ITEM_RAW_RABBIT), ITEM_COOKED_RABBIT);
    CHECK_EQ_INT(item_tile(ITEM_SADDLE) != item_tile(ITEM_RAW_RABBIT) &&
                 item_tile(ITEM_RAW_RABBIT) != item_tile(ITEM_COOKED_RABBIT) && item_tile(ITEM_SADDLE) > 0, 1);
}

static void wild_t_groups(void)
{
    int cx, cz, n, horses = 0, mx, mz, bad = 0;

    CHECK_EQ_INT(wild_group_kind(CREATURE_PIG, BIOME_SNOWY_PLAINS), CREATURE_RABBIT);
    CHECK_EQ_INT(wild_group_kind(CREATURE_COW, BIOME_SNOWY_TAIGA), CREATURE_RABBIT);
    CHECK_EQ_INT(wild_group_kind(CREATURE_SHEEP, BIOME_DESERT), CREATURE_RABBIT);
    CHECK_EQ_INT(wild_group_kind(CREATURE_SHEEP, BIOME_PLAINS), CREATURE_SHEEP);
    CHECK_EQ_INT(wild_ground_ok(CREATURE_PIG, BLOCK_GRASS) && wild_ground_ok(CREATURE_HORSE, BLOCK_GRASS), 1);
    CHECK_EQ_INT(wild_ground_ok(CREATURE_PIG, BLOCK_SAND) || wild_ground_ok(CREATURE_HORSE, BLOCK_SNOW), 0);
    CHECK_EQ_INT(wild_ground_ok(CREATURE_RABBIT, BLOCK_SAND) && wild_ground_ok(CREATURE_RABBIT, BLOCK_SNOWY_GRASS) &&
                 wild_ground_ok(CREATURE_RABBIT, BLOCK_SNOW_LAYER) && wild_ground_ok(CREATURE_RABBIT, BLOCK_SNOW), 1);
    CHECK_EQ_INT(wild_ground_ok(CREATURE_RABBIT, BLOCK_STONE), 0);
    for (cz = -20; cz < 20; cz++)
        for (cx = -20; cx < 20; cx++) {
            n = wild_horse_group(77u, cx, cz, &mx, &mz);
            if (n == 0)
                continue;
            horses++;
            bad += n < CREATURE_GROUP_MIN || n > CREATURE_GROUP_MAX || mx - cx * CHUNK_SIZE < 4 ||
                   mx - cx * CHUNK_SIZE > 11 || mz - cz * CHUNK_SIZE < 4 || mz - cz * CHUNK_SIZE > 11;
        }
    CHECK_EQ_INT(bad, 0);
    CHECK_EQ_INT(horses >= 1600 / WILD_HORSE_ONE_IN / 2 && horses <= 1600 / WILD_HORSE_ONE_IN * 2, 1);
}

/* A seed and a small-world chunk whose own group is none but a horse group's
 * is: *cx, *cz. */
static uint32_t horse_seed(int *cx, int *cz)
{
    uint32_t seed;
    int kind, mx, mz;

    for (seed = 1; seed < 5000; seed++)
        for (*cz = SMALL_MIN; *cz < SMALL_MIN + SMALL_CHUNKS; (*cz)++)
            for (*cx = SMALL_MIN; *cx < SMALL_MIN + SMALL_CHUNKS; (*cx)++)
                if (creature_group(seed, *cx, *cz, &kind, &mx, &mz) == 0 && wild_horse_group(seed, *cx, *cz, &mx, &mz) > 0)
                    return seed;
    return 0;
}

static void wild_t_spawn(void)
{
    uint32_t seed;
    int cx, cz, kind, mx, mz, made;

    /* Snowy land: a group there is rabbits, standing on snow. */
    for (seed = 1; seed < 100; seed++)
        if (creature_group(seed, 0, 0, &kind, &mx, &mz) > 0)
            break;
    wild_floor(BLOCK_SNOW, BIOME_SNOWY_PLAINS);
    s_w.seed = seed;
    made = creatures_make_chunk(&s_cs, &s_w, 0, 0);
    CHECK_EQ_INT(made > 0 && live_of(CREATURE_RABBIT) == made, 1);
    wild_floor(BLOCK_SNOW, BIOME_PLAINS); /* a pig on snow: no (as before) */
    s_w.seed = seed;
    CHECK_EQ_INT(creatures_make_chunk(&s_cs, &s_w, 0, 0), 0);
    /* Horses in the plains on grass; none in a forest. */
    seed = horse_seed(&cx, &cz);
    CHECK_EQ_INT(seed != 0, 1);
    wild_floor(BLOCK_GRASS, BIOME_PLAINS);
    s_w.seed = seed;
    made = creatures_make_chunk(&s_cs, &s_w, cx, cz);
    CHECK_EQ_INT(made > 0 && live_of(CREATURE_HORSE) == made, 1);
    CHECK_EQ_INT(s_cs.c[0].saddled || s_cs.c[0].ridden, 0);
    wild_floor(BLOCK_GRASS, BIOME_FOREST);
    s_w.seed = seed;
    CHECK_EQ_INT(creatures_make_chunk(&s_cs, &s_w, cx, cz), 0);
    CHECK_EQ_INT(wild_chunk_group(&s_w, cx, cz, &kind, &mx, &mz), 0);
}

static void wild_t_saddle(void)
{
    Creature *c;

    wild_floor(BLOCK_STONE, BIOME_PLAINS);
    c = wild_put(0, CREATURE_HORSE, 0.5f, L + 1.0f, 0.5f);
    CHECK_EQ_INT(horse_rideable(c), 0); /* no saddle: not ridden */
    CHECK_EQ_INT(horse_saddle(c, ITEM_LEATHER), 0);
    CHECK_EQ_INT(horse_saddle(c, ITEM_SADDLE), 1);
    CHECK_EQ_INT(c->saddled && horse_rideable(c), 1);
    CHECK_EQ_INT(horse_saddle(c, ITEM_SADDLE), 0); /* one saddle a horse */
    c->ridden = true;
    CHECK_EQ_INT(horse_rideable(c), 0); /* one rider */
    c->ridden = false;
    CHECK_EQ_INT(horse_saddle(wild_put(1, CREATURE_PIG, 3.5f, L + 1.0f, 0.5f), ITEM_SADDLE), 0);
    CHECK_EQ_INT(horse_saddle_drop(c), ITEM_SADDLE);
    CHECK_EQ_INT(horse_saddle_drop(&s_cs.c[1]), BLOCK_AIR);
    /* Killed in a survival world, a saddled horse drops its saddle. */
    dropped_init(&s_d);
    use_shot(&s_d, &s_cs, &SURV, 0, 99, 1.0f, 0.0f);
    {
        int k, saddles = 0;

        for (k = 0; k < DROPPED_MAX; k++)
            saddles += s_d.d[k].live && s_d.d[k].id == ITEM_SADDLE ? s_d.d[k].count : 0;
        CHECK_EQ_INT(saddles, 1);
    }
}

/* A sea over the small world: stone to TERRAIN_SEA - 6, water to TERRAIN_SEA. */
static void sea(void)
{
    int x, z, y;

    test_world_cleared(&s_w);
    for (z = -32; z < 32; z++)
        for (x = -32; x < 32; x++) {
            world_set(&s_w, x, TERRAIN_SEA - 6, z, BLOCK_STONE);
            for (y = TERRAIN_SEA - 5; y <= TERRAIN_SEA; y++)
                world_set(&s_w, x, y, z, BLOCK_WATER);
        }
    creatures_init(&s_cs);
}

static void wild_t_fish(void)
{
    int cx, cz, n, fish = 0, both = 0, mx, mz, sx, sz, made = 0, k;
    uint32_t seed;

    for (cz = -20; cz < 20; cz++)
        for (cx = -20; cx < 20; cx++) {
            n = wild_fish_group(77u, cx, cz, &mx, &mz);
            fish += n > 0;
            both += n > 0 && creature_squid_group(77u, cx, cz, &sx, &sz) > 0;
        }
    CHECK_EQ_INT(both, 0); /* a squid chunk has squid alone */
    CHECK_EQ_INT(fish >= 1600 / WILD_FISH_ONE_IN / 4 && fish <= 1600 / WILD_FISH_ONE_IN * 2, 1);
    sea();
    for (seed = 1; seed < 200 && made == 0; seed++) {
        s_w.seed = seed;
        made = wild_fish_make(&s_cs, &s_w, 0, 0);
    }
    CHECK_EQ_INT(made > 0 && wild_fishes(&s_cs) == made && live_of(CREATURE_FISH) == made, 1);
    for (k = 0; k < CREATURE_MAX; k++)
        if (s_cs.c[k].live) {
            CHECK_EQ_INT(s_cs.c[k].afloat, 1);
            CHECK_EQ_INT(world_get(&s_w, (int)floorf(s_cs.c[k].x), (int)floorf(s_cs.c[k].y), (int)floorf(s_cs.c[k].z)),
                         BLOCK_WATER);
        }
    /* In water a fish floats: a second of steps, it has not sunk to the floor. */
    {
        Creature *c = wild_put(0, CREATURE_FISH, 0.5f, TERRAIN_SEA - 2.0f, 0.5f);
        int f;

        c->afloat = true;
        for (f = 0; f < 30; f++)
            creatures_step(&s_cs, &s_w, DT);
        CHECK_EQ_INT(c->y > TERRAIN_SEA - 4.0f, 1);
    }
    /* Never more than WILD_FISH_MAX. */
    for (seed = 1; seed < 400; seed++) {
        s_w.seed = seed;
        for (cz = SMALL_MIN; cz < SMALL_MIN + SMALL_CHUNKS; cz++)
            for (cx = SMALL_MIN; cx < SMALL_MIN + SMALL_CHUNKS; cx++)
                wild_fish_make(&s_cs, &s_w, cx, cz);
    }
    CHECK_EQ_INT(wild_fishes(&s_cs), WILD_FISH_MAX);
    /* Far from the player, they are let go. */
    wild_fish_keep(&s_cs, &s_w, 5000.0f, 5000.0f);
    CHECK_EQ_INT(wild_fishes(&s_cs), 0);
    /* The keeper, looking round the player in turn, makes them. */
    for (seed = 1; seed < 200 && wild_fishes(&s_cs) == 0; seed++) {
        int f, side = 2 * CREATURE_SQUID_RING + 1;

        s_w.seed = seed;
        creatures_init(&s_cs);
        for (f = 0; f < side * side; f++)
            wild_fish_keep(&s_cs, &s_w, 0.5f, 0.5f);
    }
    CHECK_EQ_INT(wild_fishes(&s_cs) > 0, 1);
}

static void wild_t_models(void)
{
    Creature c;
    int n;

    memset(&c, 0, sizeof c);
    c.live = true;
    c.kind = CREATURE_HORSE;
    n = creature_mesh(s_v, &c);
    CHECK_EQ_INT(n, CREATURE_HORSE_PARTS * 36);
    c.saddled = true;
    n = creature_mesh(s_v, &c);
    CHECK_EQ_INT(n, (CREATURE_HORSE_PARTS + CREATURE_SADDLE_PARTS) * 36);
    CHECK_EQ_INT(n <= CREATURE_VERTS_MAX, 1);
    c.kind = CREATURE_RABBIT;
    c.saddled = false;
    CHECK_EQ_INT(creature_mesh(s_v, &c), CREATURE_RABBIT_PARTS * 36);
    c.kind = CREATURE_FISH;
    CHECK_EQ_INT(creature_mesh(s_v, &c), CREATURE_FISH_PARTS * 36);
}

static void wild_t_loot(void)
{
    static Box b;
    int seed, k, saddles = 0;

    for (seed = 0; seed < 200; seed++) {
        memset(&b, 0, sizeof b);
        loot_fill(&b, LOOT_DUNGEON, (uint32_t)seed, 0, 10, 0);
        for (k = 0; k < BOX_SLOTS; k++)
            saddles += b.block[k] == ITEM_SADDLE;
    }
    CHECK_EQ_INT(saddles > 0, 1); /* a dungeon chest may hold a saddle */
}

void test_wild(void)
{
    wild_t_kinds();
    wild_t_groups();
    wild_t_spawn();
    wild_t_saddle();
    test_wild_ride(); /* test_wild_ride.c */
    wild_t_fish();
    wild_t_models();
    wild_t_loot();
}
