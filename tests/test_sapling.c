#include <string.h>

#include "blk.h"
#include "block.h"
#include "chunk.h"
#include "dropped.h"
#include "farm.h"
#include "gamemode.h"
#include "item.h"
#include "light.h"
#include "place.h"
#include "player.h"
#include "sapling.h"
#include "test.h"
#include "trees.h"
#include "use.h"
#include "world.h"

/* blk- group: saplings drop from leaves about 1 in 20 (the apple kept),
 * go down on grass, snowy grass, dirt or farmland, and grow into the
 * generator's tree on the farm clock's picks; a dark oak only from a 2 x 2,
 * a 2 x 2 of jungle saplings a giant jungle tree. */

#define L 64 /* the ground's top is L - 1 */

static World s_w;
static Dropped s_d;
static const GameRules k_survival = { GAMEMODE_SURVIVAL, DEATH_NORMAL };

static int log_of(int k) { return k == 0 ? BLOCK_LOG : BLOCK_BIRCH_LOG + k - 1; }

/* A cleared world with a grass floor under y L. */
static void floor_grass(void)
{
    int x, z;

    test_world_cleared(&s_w);
    for (z = -32; z < 32; z++)
        for (x = -32; x < 32; x++)
            world_set(&s_w, x, L - 1, z, BLOCK_GRASS);
}

/* How many of block lie within r columns of (x, z), y L .. L + 40. */
static int around(int x, int z, int r, int block)
{
    int dx, dz, y, n = 0;

    for (dz = -r; dz <= r; dz++)
        for (dx = -r; dx <= r; dx++)
            for (y = L; y < L + 40; y++)
                n += world_get(&s_w, x + dx, y, z + dz) == block;
    return n;
}

/* Every sapling but the dark oak's grows alone into its wood's tree. */
static void grow_each(void)
{
    int k;

    for (k = 0; k < 6; k++) {
        int s = BLOCK_OAK_SAPLING + k;

        floor_grass();
        world_set(&s_w, 0, L, 0, s);
        if (s == BLOCK_DARK_OAK_SAPLING) {
            CHECK_EQ_INT(sapling_grow(&s_w, 0, L, 0, 7u), 0);
            CHECK_EQ_INT(world_get(&s_w, 0, L, 0), s); /* waits, unchanged */
            CHECK_EQ_INT(world_get(&s_w, 0, L - 1, 0), BLOCK_GRASS);
            continue;
        }
        CHECK_EQ_INT(sapling_grow(&s_w, 0, L, 0, 7u + k), 1);
        CHECK_EQ_INT(world_get(&s_w, 0, L, 0), log_of(k));
        CHECK_EQ_INT(world_get(&s_w, 0, L + 1, 0), log_of(k));
        CHECK_EQ_INT(world_get(&s_w, 0, L - 1, 0), BLOCK_DIRT);
        CHECK_EQ_INT(around(0, 0, TREES_REACH, BLOCK_OAK_LEAVES + k) > 8, 1);
        CHECK_EQ_INT(around(0, 0, TREES_REACH + 3, log_of(k)) ==
                     around(0, 0, TREES_REACH, log_of(k)), 1); /* nothing past its reach */
    }
    /* Not a sapling, or the bottom of the world: nothing. */
    floor_grass();
    world_set(&s_w, 0, L, 0, BLOCK_POPPY);
    CHECK_EQ_INT(sapling_grow(&s_w, 0, L, 0, 1u), 0);
    world_set(&s_w, 0, 0, 0, BLOCK_OAK_SAPLING);
    CHECK_EQ_INT(sapling_grow(&s_w, 0, 0, 0, 1u), 0);
}

/* A 2 x 2: dark oak and the giant jungle tree, from any of the four. */
static void grow_square(void)
{
    static const int from[2][2] = { { 0, 0 }, { 1, 1 } };
    int k, i, j;

    for (k = 0; k < 2; k++)
        for (j = 0; j < 2; j++) {
            int s = k == 0 ? BLOCK_DARK_OAK_SAPLING : BLOCK_JUNGLE_SAPLING;
            int lg = k == 0 ? BLOCK_DARK_OAK_LOG : BLOCK_JUNGLE_LOG;

            floor_grass();
            for (i = 0; i < 4; i++)
                world_set(&s_w, 4 + (i & 1), L, 4 + (i >> 1), s);
            CHECK_EQ_INT(sapling_grow(&s_w, 4 + from[j][0], L, 4 + from[j][1], 3u), 1);
            for (i = 0; i < 4; i++) {
                CHECK_EQ_INT(world_get(&s_w, 4 + (i & 1), L, 4 + (i >> 1)), lg);
                CHECK_EQ_INT(world_get(&s_w, 4 + (i & 1), L + 2, 4 + (i >> 1)), lg);
            }
        }
    /* Three dark oak saplings and a fourth of jungle: no square, no tree. */
    floor_grass();
    for (i = 0; i < 4; i++)
        world_set(&s_w, 4 + (i & 1), L, 4 + (i >> 1), i == 3 ? BLOCK_JUNGLE_SAPLING : BLOCK_DARK_OAK_SAPLING);
    for (i = 0; i < 3; i++)
        CHECK_EQ_INT(sapling_grow(&s_w, 4 + (i & 1), L, 4 + (i >> 1), 3u), 0);
}

/* No room: a block in the trunk's way, the world's edge or its top, or an
 * unloaded chunk. Nothing changes; leaves never take a solid block. */
static void grow_room(void)
{
    int dx, dz, y, kept = 0, grew;

    floor_grass();
    world_set(&s_w, 0, L, 0, BLOCK_OAK_SAPLING);
    world_set(&s_w, 0, L + 2, 0, BLOCK_STONE);
    CHECK_EQ_INT(sapling_grow(&s_w, 0, L, 0, 5u), 0);
    CHECK_EQ_INT(world_get(&s_w, 0, L, 0), BLOCK_OAK_SAPLING);
    CHECK_EQ_INT(world_get(&s_w, 0, L - 1, 0), BLOCK_GRASS);
    CHECK_EQ_INT(around(0, 0, TREES_REACH, BLOCK_OAK_LEAVES), 0);
    /* The last loaded column (x 31): the tree would leave the loaded chunks. */
    world_set(&s_w, 31, L, 0, BLOCK_BIRCH_SAPLING);
    CHECK_EQ_INT(sapling_grow(&s_w, 31, L, 0, 5u), 0);
    CHECK_EQ_INT(world_get(&s_w, 31, L, 0), BLOCK_BIRCH_SAPLING);
    world_set(&s_w, 0, WORLD_HEIGHT - 3, 8, BLOCK_SPRUCE_SAPLING);
    world_set(&s_w, 0, WORLD_HEIGHT - 4, 8, BLOCK_GRASS);
    CHECK_EQ_INT(sapling_grow(&s_w, 0, WORLD_HEIGHT - 3, 8, 5u), 0);
    /* Glass round the crown, clear of the trunk: the tree grows round it. */
    floor_grass();
    world_set(&s_w, 0, L, 0, BLOCK_OAK_SAPLING);
    for (dz = -2; dz <= 2; dz++)
        for (dx = -2; dx <= 2; dx++)
            for (y = L + 2; y < L + 9; y++)
                if (dx != 0 || dz != 0)
                    world_set(&s_w, dx, y, dz, BLOCK_GLASS);
    grew = sapling_grow(&s_w, 0, L, 0, 5u);
    CHECK_EQ_INT(grew, 1);
    for (dz = -2; dz <= 2; dz++)
        for (dx = -2; dx <= 2; dx++)
            for (y = L + 2; y < L + 9; y++)
                kept += (dx != 0 || dz != 0) && world_get(&s_w, dx, y, dz) == BLOCK_GLASS;
    CHECK_EQ_INT(kept, 24 * 7);
    CHECK_EQ_INT(world_get(&s_w, 0, L, 0), BLOCK_LOG);
}

/* Where one may go: on grass, snowy grass, dirt or farmland only. */
static void ground(void)
{
    static const int ok[4] = { BLOCK_GRASS, BLOCK_SNOWY_GRASS, BLOCK_DIRT, BLOCK_FARMLAND };
    static const int no[5] = { BLOCK_STONE, BLOCK_SAND, BLOCK_PLANKS, BLOCK_AIR, BLOCK_WATER };
    Player p = { 20.5f, (float)L, 20.5f, 0.0f, true };
    int i, px, py, pz;

    for (i = 0; i < 4; i++)
        CHECK_EQ_INT(sapling_ground_ok(ok[i]), 1);
    for (i = 0; i < 5; i++)
        CHECK_EQ_INT(sapling_ground_ok(no[i]), 0);
    test_world_cleared(&s_w);
    world_set(&s_w, 0, L - 1, 0, BLOCK_GRASS);
    world_set(&s_w, 3, L - 1, 0, BLOCK_STONE);
    {
        RayHit on = { 0, L - 1, 0, FACE_POS_Y, 1.0f };
        RayHit off = { 3, L - 1, 0, FACE_POS_Y, 1.0f };

        CHECK_EQ_INT(place_block(&s_w, &p, &off, BLOCK_ACACIA_SAPLING, &px, &py, &pz), 0);
        CHECK_EQ_INT(world_get(&s_w, 3, L, 0), BLOCK_AIR);
        CHECK_EQ_INT(place_block(&s_w, &p, &on, BLOCK_ACACIA_SAPLING, &px, &py, &pz), 1);
        CHECK_EQ_INT(world_get(&s_w, 0, L, 0), BLOCK_ACACIA_SAPLING);
    }
}

/* About 1 in SAPLING_DROP_CHANCE leaves drop their own sapling, apart
 * from the apple; nothing else drops one. */
static void drops(void)
{
    int x, z, k, i, n = 0, apples = 0, both = 0, other = 0;

    for (z = 0; z < 80; z++)
        for (x = 0; x < 80; x++) {
            bool s = sapling_drops(1234u, x, L, z, BLOCK_OAK_LEAVES);
            bool a = item_apple_drops(1234u, x, L, z, BLOCK_OAK_LEAVES);

            n += s;
            apples += a;
            both += s && a;
            other += sapling_drops(1234u, x, L, z, BLOCK_STONE) + sapling_drops(1234u, x, L, z, BLOCK_LOG);
        }
    CHECK_EQ_INT(n >= 6400 / SAPLING_DROP_CHANCE * 8 / 10 && n <= 6400 / SAPLING_DROP_CHANCE * 12 / 10, 1);
    CHECK_EQ_INT(apples > 0, 1);
    CHECK_EQ_INT(both < n / 4, 1); /* not the apple's cells */
    CHECK_EQ_INT(other, 0);
    /* Breaking leaves in a survival world: their own wood's sapling pops. */
    for (k = 0; k < 6; k++) {
        int seen = 0, none = 0;

        for (x = 0; x < 400 && !sapling_drops(99u, x, L, 0, BLOCK_OAK_LEAVES + k); x++)
            ;
        CHECK_EQ_INT(x < 400, 1);
        dropped_init(&s_d);
        use_broke(&s_d, &k_survival, 99u, x, L, 0, BLOCK_OAK_LEAVES + k, BLOCK_AIR, BLOCK_AIR);
        for (i = 0; i < DROPPED_MAX; i++)
            seen += s_d.d[i].live && s_d.d[i].id == BLOCK_OAK_SAPLING + k;
        CHECK_EQ_INT(seen, 1);
        /* A cell that drops none: no sapling. */
        for (x = 0; x < 400 && sapling_drops(99u, x, L, 0, BLOCK_OAK_LEAVES + k); x++)
            ;
        dropped_init(&s_d);
        use_broke(&s_d, &k_survival, 99u, x, L, 0, BLOCK_OAK_LEAVES + k, BLOCK_AIR, BLOCK_AIR);
        for (i = 0; i < DROPPED_MAX; i++)
            none += s_d.d[i].live && block_is_sapling(s_d.d[i].id);
        CHECK_EQ_INT(none, 0);
    }
}

/* The farm clock grows a sapling as it grows wheat, and says where. */
static void farm(void)
{
    FarmClock f;
    int at[3], box[4], k, done = 0;

    floor_grass();
    farm_clock_init(&f, 4321u);
    world_set(&s_w, 5, L, 5, BLOCK_OAK_SAPLING);
    for (k = 0; k < 4000 && !done; k++)
        done = farm_grow(&f, &s_w, 0, 0, 1000.0f * FARM_STAGE_SECONDS, at);
    CHECK_EQ_INT(done, 1);
    CHECK_EQ_INT(at[0] == 5 && at[1] == L && at[2] == 5, 1);
    CHECK_EQ_INT(world_get(&s_w, 5, L, 5), BLOCK_LOG);
    /* The meshes to rebuild: every chunk the tree can touch, and with
     * torch light's reach the ones to mark stale; wheat says no. */
    CHECK_EQ_INT(sapling_tree_box(&s_w, 5, L, 5, 0, box), 1);
    CHECK_EQ_INT(box[0] == block_to_chunk(5 - TREES_REACH - 2) && box[2] == block_to_chunk(5 + TREES_REACH + 2), 1);
    CHECK_EQ_INT(box[0] == -1 && box[1] == -1 && box[2] == 0 && box[3] == 0, 1);
    CHECK_EQ_INT(sapling_tree_box(&s_w, 5, L, 5, LIGHT_REACH, box), 1);
    CHECK_EQ_INT(box[0] == block_to_chunk(5 - 2 - TREES_REACH - LIGHT_REACH) && box[2] == 1, 1);
    /* The mesh ring's block decides the edge: a log at x 8 reaches x 16
     * (the next chunk), one at z 7 reaches z -1. */
    world_set(&s_w, 8, L + 20, 7, BLOCK_LOG);
    CHECK_EQ_INT(sapling_tree_box(&s_w, 8, L + 20, 7, 0, box), 1);
    CHECK_EQ_INT(box[0] * 1000 + box[1] * 100 + box[2] * 10 + box[3], 0 - 100 + 10 + 0);
    world_set(&s_w, 5, L, 5, BLOCK_WHEAT);
    CHECK_EQ_INT(sapling_tree_box(&s_w, 5, L, 5, 0, box), 0);
}

void test_sapling(void)
{
    grow_each();
    grow_square();
    grow_room();
    ground();
    drops();
    farm();
}
