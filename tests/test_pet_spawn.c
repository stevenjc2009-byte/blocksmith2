#include <math.h>
#include <string.h>

#include "block.h"
#include "creature.h"
#include "pet.h"
#include "terrain.h"
#include "test.h"
#include "test_pet.h"
#include "village.h"

/* pets- group: the wolf packs and the village cats (pet_spawn.c). The rest
 * is test_pet.c. */

static VillagePlan s_plan;

/* A seed with a pack in a chunk of the small world, in a forest-like biome or not. */
static uint32_t pack_seed(bool forest, int *mx, int *mz, int *n)
{
    uint32_t seed;
    int cx, cz;

    for (seed = 1; seed < 20000; seed++)
        for (cz = SMALL_MIN; cz < SMALL_MIN + SMALL_CHUNKS; cz++)
            for (cx = SMALL_MIN; cx < SMALL_MIN + SMALL_CHUNKS; cx++) {
                *n = pet_wolf_group(seed, cx, cz, mx, mz);
                if (*n > 0 && pet_wolf_biome(terrain_biome(seed, *mx, *mz)) == forest)
                    return seed;
            }
    return 0;
}

static int count_kind(int kind, bool tamed)
{
    int k, n = 0;

    for (k = 0; k < CREATURE_MAX; k++)
        n += pt_cs.c[k].live && pt_cs.c[k].kind == kind && ((pt_cs.c[k].pet & CREATURE_PET_TAMED) != 0) == tamed;
    return n;
}

static void test_spawn(void)
{
    int mx, mz, n, k, groups = 0, cx, big = 0, made, near_col = 1;
    float px, pz;
    uint32_t seed;

    CHECK_EQ_INT(pet_wolf_biome(BIOME_FOREST) && pet_wolf_biome(BIOME_TAIGA) && pet_wolf_biome(BIOME_SNOWY_TAIGA) &&
                     pet_wolf_biome(BIOME_BIRCH_FOREST) && pet_wolf_biome(BIOME_DARK_FOREST), 1);
    CHECK_EQ_INT(pet_wolf_biome(BIOME_PLAINS) || pet_wolf_biome(BIOME_DESERT) || pet_wolf_biome(BIOME_OCEAN), 0);
    /* Packs: one chunk in 20, 2 to 4 wolves, the column inside the chunk. */
    for (cx = 0; cx < 2000; cx++) {
        n = pet_wolf_group(99u, cx, -cx / 3, &mx, &mz);
        groups += n > 0;
        big += n >= PET_PACK_MIN && n <= PET_PACK_MAX;
        if (n > 0)
            near_col &= mx >= cx * 16 + 4 && mx < cx * 16 + 12 && mz >= (-cx / 3) * 16 + 4 && mz < (-cx / 3) * 16 + 12;
    }
    CHECK_EQ_INT(groups > 60 && groups < 140, 1);
    CHECK_EQ_INT(big, groups);
    CHECK_EQ_INT(near_col, 1);

    /* A forest chunk's pack is made, once, on grass, round its column. */
    seed = pack_seed(true, &mx, &mz, &n);
    CHECK_EQ_INT(seed != 0, 1);
    pt_world(seed);
    px = (float)mx - 6.5f;
    pz = (float)mz + 0.5f;
    for (k = 0; k < 49; k++)
        pets_keep(&pt_cs, &pt_w, px, pz);
    made = count_kind(CREATURE_WOLF, false);
    CHECK_EQ_INT(made <= PET_WILD_MAX, 1);
    CHECK_EQ_INT(count_kind(CREATURE_CAT, false), 0);
    near_col = 0; /* wolves in this pack's column: 1 to n; others are other packs' */
    for (k = 0; k < CREATURE_MAX; k++)
        if (pt_cs.c[k].live) {
            CHECK_NEAR(pt_cs.c[k].y, 11.0f, 0.01f);
            near_col += fabsf(pt_cs.c[k].x - (float)mx) <= 4.0f && fabsf(pt_cs.c[k].z - (float)mz) <= 4.0f;
        }
    CHECK_EQ_INT(near_col >= 1 && near_col <= n, 1);
    for (k = 0; k < 4 * 49; k++)
        pets_keep(&pt_cs, &pt_w, px, pz);
    CHECK_EQ_INT(count_kind(CREATURE_WOLF, false), made); /* not made again where they stand */
    /* A wild one far off goes; a tamed one never does. */
    pt_at(CREATURE_MAX - 1, CREATURE_WOLF, 400.5f, 0.5f, 3u);
    pt_at(CREATURE_MAX - 2, CREATURE_WOLF, 400.5f, 9.5f, 3u)->pet = CREATURE_PET_TAMED;
    pets_keep(&pt_cs, &pt_w, px, pz);
    CHECK_EQ_INT(pt_cs.c[CREATURE_MAX - 1].live, 0);
    CHECK_EQ_INT(pt_cs.c[CREATURE_MAX - 2].live, 1);

    /* A chunk of another biome: none. */
    seed = pack_seed(false, &mx, &mz, &n);
    CHECK_EQ_INT(seed != 0, 1);
    pt_world(seed);
    px = (float)mx - 6.5f;
    pz = (float)mz + 0.5f;
    for (k = 0; k < 49; k++)
        pets_keep(&pt_cs, &pt_w, px, pz);
    CHECK_EQ_INT(count_kind(CREATURE_WOLF, false), 0);

    /* Never more than PET_WILD_MAX wild. */
    seed = pack_seed(true, &mx, &mz, &n);
    pt_world(seed);
    px = (float)mx - 6.5f;
    pz = (float)mz + 0.5f;
    for (k = 0; k < PET_WILD_MAX; k++)
        pt_at(k, CREATURE_WOLF, px + 8.5f, pz - 8.5f + (float)k * 0.5f, 3u);
    for (k = 0; k < 49; k++)
        pets_keep(&pt_cs, &pt_w, px, pz);
    CHECK_EQ_INT(count_kind(CREATURE_WOLF, false), PET_WILD_MAX);
}

static void test_cats(void)
{
    int k, cats;
    uint32_t seed = 0x5EEDu;

    /* A village planned about (8, 8) of region (0, 0): its cats, a cat or two, within 4 of the well. */
    pt_world(seed);
    memset(&s_plan, 0, sizeof s_plan);
    s_plan.valid = true;
    s_plan.cx = 8;
    s_plan.cz = 8;
    village_cache_put(seed, 0, 0, &s_plan);
    for (k = 0; k < 49; k++)
        pets_keep(&pt_cs, &pt_w, -20.5f, -20.5f);
    cats = count_kind(CREATURE_CAT, false);
    CHECK_EQ_INT(cats >= PET_CAT_MIN && cats <= PET_CAT_MAX, 1);
    for (k = 0; k < CREATURE_MAX; k++)
        if (pt_cs.c[k].live && pt_cs.c[k].kind == CREATURE_CAT) {
            CHECK_EQ_INT(fabsf(pt_cs.c[k].x - 8.5f) <= 5.0f && fabsf(pt_cs.c[k].z - 8.5f) <= 5.0f, 1);
            CHECK_NEAR(pt_cs.c[k].y, 11.0f, 0.01f);
        }
    for (k = 0; k < 4 * 49; k++)
        pets_keep(&pt_cs, &pt_w, -20.5f, -20.5f);
    CHECK_EQ_INT(count_kind(CREATURE_CAT, false), cats); /* once */
    /* No plan made yet for this seed: no cats (and no hitch of making one). */
    pt_world(seed + 1);
    for (k = 0; k < 49; k++)
        pets_keep(&pt_cs, &pt_w, -20.5f, -20.5f);
    CHECK_EQ_INT(count_kind(CREATURE_CAT, false), 0);
    CHECK_EQ_INT(village_cached(seed + 1, 0, 0), 0);
}


void test_pet_spawn(void)
{
    test_spawn();
    test_cats();
}
