#include <string.h>

#include "blocktex.h"
#include "blocktex_internal.h"
#include "block.h"
#include "break.h"
#include "chunk_mesh.h"
#include "chunk_state.h"
#include "crops.h"
#include "dim.h"
#include "dim_crop.h"
#include "farm.h"
#include "item.h"
#include "shape_world.h"
#include "test.h"
#include "test_dim1.h"
#include "use.h"

/* DIM-17: a dimension's crop farmed at home. The underworld's ash now and
 * then breaks to ember seeds; planted on farmland at home they grow as
 * wheat does, marked as the underworld's, and ripe give ember wheat (food)
 * and more ember seeds, so the field keeps going. */

#define L 64
#define FRAME (1.0f / 30.0f)

static World s_w;
static Dropped s_d;
static Survival s_s;
static Hotbar s_hb;
static const GameRules k_survival = { GAMEMODE_SURVIVAL, DEATH_NORMAL };
static const GameRules k_creative = { GAMEMODE_CREATIVE, DEATH_NORMAL };

/* How many of id the drops hold, in all. */
static int held(int id)
{
    int i, n = 0;

    for (i = 0; i < DROPPED_MAX; i++)
        n += s_d.d[i].live && s_d.d[i].id == id ? s_d.d[i].count : 0;
    return n;
}

static void rows(void)
{
    const DimInfo *u = dim_info(DIM_UNDER);

    CHECK_EQ_INT(u->crop_from, BLOCK_ASHSAND);
    CHECK_EQ_INT(u->crop_seed, ITEM_EMBER_SEEDS);
    CHECK_EQ_INT(u->crop_yield, ITEM_EMBER_WHEAT);
    CHECK_EQ_INT(dim_info(DIM_HOME)->crop_seed, 0);
    CHECK_EQ_INT(dim_crop_of(BLOCK_WHEAT, DIM_UNDER), DIM_UNDER);
    CHECK_EQ_INT(dim_crop_of(BLOCK_WHEAT_RIPE, DIM_UNDER), DIM_UNDER);
    CHECK_EQ_INT(dim_crop_of(BLOCK_WHEAT, DIM_HOME), 0);
    CHECK_EQ_INT(dim_crop_of(BLOCK_WHEAT, DIM_COUNT), 0);
    CHECK_EQ_INT(dim_crop_of(BLOCK_CARROTS, DIM_UNDER), 0);
    CHECK_EQ_INT(dim_crop_of(BLOCK_FARMLAND, DIM_UNDER), 0);
    CHECK_EQ_INT(dim_crop_planted(ITEM_EMBER_SEEDS), DIM_UNDER);
    CHECK_EQ_INT(dim_crop_planted(ITEM_SEEDS), 0);
    CHECK_EQ_INT(dim_crop_planted(BLOCK_AIR), 0);
}

/* About one ash in DIM_CROP_SEED_ONE_IN gives a seed; nothing else does. */
static void seed_rate(void)
{
    int x, z, n = 0, bad = 0, total = 64 * 64;

    for (z = 0; z < 64; z++)
        for (x = 0; x < 64; x++) {
            int got = dim_crop_seed_drop(2026u, x, 30, z, BLOCK_ASHSAND);

            n += got == ITEM_EMBER_SEEDS;
            bad += got != 0 && got != ITEM_EMBER_SEEDS;
            bad += dim_crop_seed_drop(2026u, x, 30, z, BLOCK_STONE) != 0;
            bad += dim_crop_seed_drop(2026u, x, 30, z, BLOCK_AIR) != 0;
        }
    CHECK_EQ_INT(bad, 0);
    CHECK_EQ_INT(n >= total / DIM_CROP_SEED_ONE_IN * 8 / 10 && n <= total / DIM_CROP_SEED_ONE_IN * 12 / 10, 1);
}

/* An ash mined in survival: its seed where the place says, the ash itself
 * elsewhere; in creative nothing. */
static void ash_broke(void)
{
    int x, hit = -1, miss = -1;

    for (x = 0; x < 64 && (hit < 0 || miss < 0); x++) {
        if (dim_crop_seed_drop(7u, x, 20, 5, BLOCK_ASHSAND) && hit < 0)
            hit = x;
        if (!dim_crop_seed_drop(7u, x, 20, 5, BLOCK_ASHSAND) && miss < 0)
            miss = x;
    }
    CHECK_EQ_INT(hit >= 0 && miss >= 0, 1);
    dropped_init(&s_d);
    use_broke(&s_d, &k_survival, 7u, hit, 20, 5, BLOCK_ASHSAND, BLOCK_AIR, BLOCK_AIR);
    CHECK_EQ_INT(held(ITEM_EMBER_SEEDS), 1);
    CHECK_EQ_INT(held(BLOCK_ASHSAND), 0);
    dropped_init(&s_d);
    use_broke(&s_d, &k_survival, 7u, miss, 20, 5, BLOCK_ASHSAND, BLOCK_AIR, BLOCK_AIR);
    CHECK_EQ_INT(held(ITEM_EMBER_SEEDS), 0);
    CHECK_EQ_INT(held(item_drop_of(BLOCK_ASHSAND)), 1);
    dropped_init(&s_d);
    use_broke(&s_d, &k_creative, 7u, hit, 20, 5, BLOCK_ASHSAND, BLOCK_AIR, BLOCK_AIR);
    CHECK_EQ_INT(held(ITEM_EMBER_SEEDS), 0);
}

/* Ember seeds on farmland: wheat marked the underworld's; plain seeds
 * plain wheat; off farmland nothing. */
static void plant(void)
{
    test_world_cleared(&s_w);
    world_set(&s_w, 2, L, 2, BLOCK_FARMLAND);
    world_set(&s_w, 4, L, 2, BLOCK_FARMLAND);
    world_set(&s_w, 6, L, 2, BLOCK_DIRT);
    CHECK_EQ_INT(farm_use(&s_w, ITEM_EMBER_SEEDS, 2, L, 2), FARM_PLANTED);
    CHECK_EQ_INT(world_get(&s_w, 2, L + 1, 2), BLOCK_WHEAT);
    CHECK_EQ_INT(world_shape_state(&s_w, 2, L + 1, 2), DIM_UNDER);
    CHECK_EQ_INT(farm_use(&s_w, ITEM_SEEDS, 4, L, 2), FARM_PLANTED);
    CHECK_EQ_INT(world_get(&s_w, 4, L + 1, 2), BLOCK_WHEAT);
    CHECK_EQ_INT(world_shape_state(&s_w, 4, L + 1, 2), 0);
    CHECK_EQ_INT(farm_use(&s_w, ITEM_EMBER_SEEDS, 6, L, 2), FARM_NONE);
    CHECK_EQ_INT(world_get(&s_w, 6, L + 1, 2), BLOCK_AIR);
    /* Bone meal ripens it and keeps the mark. */
    CHECK_EQ_INT(crop_bone_meal(&s_w, 2, L + 1, 2, 1u), 1);
    CHECK_EQ_INT(world_get(&s_w, 2, L + 1, 2), BLOCK_WHEAT_RIPE);
    CHECK_EQ_INT(world_shape_state(&s_w, 2, L + 1, 2), DIM_UNDER);
    CHECK_EQ_INT(crop_bone_meal(&s_w, 4, L + 1, 2, 1u), 1);
    CHECK_EQ_INT(world_shape_state(&s_w, 4, L + 1, 2), 0);
}

/* A field of ember wheat grows ripe as wheat does, every cell still marked. */
static void grow(void)
{
    FarmClock f;
    int x, z, k, ripe = 0, marked = 0, at[3];

    test_world_cleared(&s_w);
    farm_clock_init(&f, 99u);
    f.rain = true;
    for (z = 0; z < 6; z++)
        for (x = 0; x < 6; x++) {
            world_set(&s_w, x, L, z, BLOCK_FARMLAND);
            CHECK_EQ_INT(farm_use(&s_w, ITEM_EMBER_SEEDS, x, L, z), FARM_PLANTED);
        }
    for (k = 0; k < (int)(20.0f * FARM_STAGE_SECONDS * 30.0f); k++)
        farm_grow(&f, &s_w, 0, 0, FRAME, at);
    for (z = 0; z < 6; z++)
        for (x = 0; x < 6; x++) {
            ripe += world_get(&s_w, x, L + 1, z) == BLOCK_WHEAT_RIPE;
            marked += world_shape_state(&s_w, x, L + 1, z) == DIM_UNDER;
        }
    CHECK_EQ_INT(ripe, 36);
    CHECK_EQ_INT(marked, 36);
}

/* Mine the cell at (x, L + 1, 2) the game's way (break_cell(), use_mined()). */
static void mine(const GameRules *r, int x)
{
    HandBroke br;

    dropped_init(&s_d);
    survival_init(&s_s, 11.0f);
    hotbar_init(&s_hb);
    memset(&br, 0, sizeof br);
    CHECK_EQ_INT(break_cell(&s_w, x, L + 1, 2, &br), 1);
    use_mined(&s_d, &s_w, r, &s_s, &s_hb, &br, BLOCK_AIR);
}

/* Ripe ember wheat: ember wheat and ember seeds, no plain wheat or seeds;
 * young: its seed back; plain wheat as ever; creative nothing. */
static void harvest(void)
{
    test_world_cleared(&s_w);
    world_set(&s_w, 2, L, 2, BLOCK_FARMLAND);
    world_set_shape(&s_w, 2, L + 1, 2, BLOCK_WHEAT_RIPE, DIM_UNDER);
    mine(&k_survival, 2);
    CHECK_EQ_INT(held(ITEM_EMBER_WHEAT), 1);
    CHECK_EQ_INT(held(ITEM_EMBER_SEEDS) >= 1, 1);
    CHECK_EQ_INT(held(ITEM_WHEAT) + held(ITEM_SEEDS), 0);
    world_set_shape(&s_w, 2, L + 1, 2, BLOCK_WHEAT + 1, DIM_UNDER);
    mine(&k_survival, 2);
    CHECK_EQ_INT(held(ITEM_EMBER_SEEDS), 1);
    CHECK_EQ_INT(held(ITEM_EMBER_WHEAT) + held(ITEM_WHEAT) + held(ITEM_SEEDS), 0);
    world_set(&s_w, 2, L + 1, 2, BLOCK_WHEAT_RIPE);
    mine(&k_survival, 2);
    CHECK_EQ_INT(held(ITEM_WHEAT), 1);
    CHECK_EQ_INT(held(ITEM_EMBER_WHEAT) + held(ITEM_EMBER_SEEDS), 0);
    world_set_shape(&s_w, 2, L + 1, 2, BLOCK_WHEAT_RIPE, DIM_UNDER);
    mine(&k_creative, 2);
    CHECK_EQ_INT(held(ITEM_EMBER_WHEAT) + held(ITEM_EMBER_SEEDS), 0);
}

/* The items: ember wheat is food, both have their own drawn icons. */
static void items(void)
{
    int x, y, seen = 0, differ = 0;

    CHECK_EQ_INT(item_food(ITEM_EMBER_WHEAT), DIM_CROP_FOOD);
    CHECK_EQ_INT(item_food(ITEM_EMBER_SEEDS), 0);
    CHECK_EQ_INT(item_tile(ITEM_EMBER_SEEDS), TILE_EMBER_SEEDS);
    CHECK_EQ_INT(item_tile(ITEM_EMBER_WHEAT), TILE_EMBER_WHEAT);
    for (y = 0; y < 16; y++)
        for (x = 0; x < 16; x++) {
            uint32_t a = blocktex_spare_texel(TILE_EMBER_SEEDS, x, y);
            uint32_t b = blocktex_spare_texel(TILE_EMBER_WHEAT, x, y);

            seen += a != 0u && b != 0u;
            differ += a != b;
        }
    CHECK_EQ_INT(seen > 0, 1);
    CHECK_EQ_INT(differ > 16, 1);
}

/* The mark is the crop's own: marked wheat draws exactly as plain wheat. */
static void mesh(void)
{
    static Chunk c;
    static MeshVertex a[64 * MESH_FACE_VERTS], b[64 * MESH_FACE_VERTS];
    static const Chunk *const none[NB_COUNT] = { NULL, NULL, NULL, NULL };
    int na, nb;

    chunk_clear(&c);
    c.blocks[L][5][5] = BLOCK_FARMLAND;
    c.blocks[L + 1][5][5] = BLOCK_WHEAT + 2;
    na = chunk_mesh_build(&c, none, 0.0f, 0.0f, a, 64 * MESH_FACE_VERTS);
    CHECK_EQ_INT(chunk_state_set(&c, 5, L + 1, 5, DIM_UNDER), 1);
    nb = chunk_mesh_build(&c, none, 0.0f, 0.0f, b, 64 * MESH_FACE_VERTS);
    CHECK_EQ_INT(na > 0 && na == nb, 1);
    CHECK_EQ_INT(na > 0 && memcmp(a, b, (size_t)na * sizeof a[0]) == 0, 1);
}

void test_dim_crop(void)
{
    mesh();
    rows();
    seed_rate();
    ash_broke();
    plant();
    grow();
    harvest();
    items();
}
