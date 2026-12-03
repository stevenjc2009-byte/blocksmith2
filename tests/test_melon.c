#include <string.h>

#include "block.h"
#include "blocktex.h"
#include "blocktex_internal.h"
#include "chunk.h"
#include "dropped.h"
#include "farm.h"
#include "item.h"
#include "melon.h"
#include "recipe.h"
#include "test.h"
#include "tool.h"
#include "use.h"
#include "world.h"
#include "worldgen.h"

/* BUG-2 (mel- group): pumpkins and melons can be found (patches in world
 * gen) and grown: seeds plant stems on farmland, the stems grow in four
 * stages (farm_grow()) and set a fruit beside them, once; a melon breaks
 * into slices and seeds, two pumpkins craft into pumpkin seeds. */

#define L 64
#define FRAME (1.0f / 30.0f)

static World s_w;
static Dropped s_d;
static const GameRules k_surv = { .mode = GAMEMODE_SURVIVAL };

static void ids(void)
{
    int b;

    CHECK_EQ_INT(block_is_stem(BLOCK_PUMPKIN_STEM), 1);
    CHECK_EQ_INT(block_is_stem(BLOCK_MELON_STEM + 3), 1);
    CHECK_EQ_INT(block_is_stem(BLOCK_MELON), 0);
    CHECK_EQ_INT(block_is_stem(BLOCK_WHEAT), 0);
    CHECK_EQ_INT(block_stem_stage(BLOCK_MELON_STEM + 2), 2);
    CHECK_EQ_INT(block_stem_is_melon(BLOCK_MELON_STEM) && !block_stem_is_melon(BLOCK_PUMPKIN_STEM + 3), 1);
    CHECK_EQ_INT(BLOCK_STEM_LAST < BLOCK_COUNT, 1);
    for (b = BLOCK_PUMPKIN_STEM; b <= BLOCK_STEM_LAST; b++) {
        CHECK_EQ_INT(block_is_plant(b) && block_is_crop(b), 1);
        CHECK_EQ_INT(block_face_tile(b, 0), TILE_STEM_0 + block_stem_stage(b)); /* each stage its own picture */
    }
    CHECK_EQ_INT(item_is(ITEM_PUMPKIN_SEEDS) && item_is(ITEM_MELON_SEEDS) && item_is(ITEM_MELON_SLICE), 1);
    CHECK_EQ_INT(item_food(ITEM_MELON_SLICE) > 0, 1);
    CHECK_EQ_INT(item_food(ITEM_PUMPKIN_SEEDS), 0);
    CHECK_EQ_INT(item_tile(ITEM_MELON_SLICE), TILE_MELON_SLICE);
    CHECK_EQ_INT(item_drop_of(BLOCK_MELON), ITEM_MELON_SLICE);
    CHECK_EQ_INT(item_drop_of(BLOCK_MELON_STEM + 1), ITEM_MELON_SEEDS);
    CHECK_EQ_INT(item_drop_of(BLOCK_PUMPKIN_STEM), ITEM_PUMPKIN_SEEDS);
    CHECK_EQ_INT(item_drop_of(BLOCK_PUMPKIN), BLOCK_PUMPKIN);
}

/* The new tiles hold pictures: stems cut out (some texels clear, some not), the slice too. */
static void pictures(void)
{
    int t, x, y;

    for (t = TILE_STEM_0; t <= TILE_MELON_SLICE; t++) {
        int clear = 0, solid = 0;

        for (y = 0; y < 16; y++)
            for (x = 0; x < 16; x++) {
                if ((blocktex_melon_texel(t, x, y) & 0xFFu) == 0)
                    clear++;
                else
                    solid++;
            }
        CHECK_EQ_INT(clear > 0 && solid > 6, 1);
    }
}

/* bugs-8: the top and bottom of a pumpkin or melon are not the side's ribs. */
static void tops(void)
{
    static const int k_b[4] = { BLOCK_PUMPKIN, BLOCK_MELON, BLOCK_CARVED_PUMPKIN, BLOCK_JACK_O_LANTERN };
    int k;

    for (k = 0; k < 4; k++) {
        int top = block_face_tile(k_b[k], FACE_POS_Y);

        CHECK_EQ_INT(top != TILE_PUMPKIN_SIDE && top != TILE_MELON_SIDE, 1);
        CHECK_EQ_INT(block_face_tile(k_b[k], FACE_NEG_Y), top);
    }
    CHECK_EQ_INT(block_face_tile(BLOCK_PUMPKIN, FACE_POS_Y), TILE_PUMPKIN_TOP);
    CHECK_EQ_INT(block_face_tile(BLOCK_MELON, FACE_POS_Y), TILE_MELON_TOP);
    CHECK_EQ_INT(block_face_tile(BLOCK_PUMPKIN, FACE_POS_X), TILE_PUMPKIN_SIDE); /* sides as they were */
    CHECK_EQ_INT(block_face_tile(BLOCK_MELON, FACE_POS_X), TILE_MELON_SIDE);
    /* a top is a whole square (no clear texel) and not one flat colour */
    for (k = TILE_PUMPKIN_TOP; k <= TILE_MELON_TOP; k++) {
        int x, y, flat = 1;
        uint32_t first = blocktex_melon_texel(k, 0, 0);

        for (y = 0; y < 16; y++)
            for (x = 0; x < 16; x++) {
                uint32_t c = blocktex_melon_texel(k, x, y);

                CHECK_EQ_INT((c & 0xFFu) != 0, 1);
                if (c != first)
                    flat = 0;
            }
        CHECK_EQ_INT(flat, 0);
    }
}

static void planting(void)
{
    test_world_cleared(&s_w);
    world_set(&s_w, 0, L, 0, BLOCK_FARMLAND);
    world_set(&s_w, 3, L, 0, BLOCK_DIRT);
    CHECK_EQ_INT(farm_use(&s_w, ITEM_PUMPKIN_SEEDS, 0, L, 0), FARM_PLANTED);
    CHECK_EQ_INT(world_get(&s_w, 0, L + 1, 0), BLOCK_PUMPKIN_STEM);
    world_set(&s_w, 0, L + 1, 0, BLOCK_AIR);
    CHECK_EQ_INT(farm_use(&s_w, ITEM_MELON_SEEDS, 0, L, 0), FARM_PLANTED);
    CHECK_EQ_INT(world_get(&s_w, 0, L + 1, 0), BLOCK_MELON_STEM);
    CHECK_EQ_INT(farm_use(&s_w, ITEM_MELON_SEEDS, 3, L, 0), FARM_NONE); /* dirt is no soil for them */
    CHECK_EQ_INT(world_get(&s_w, 3, L + 1, 0), BLOCK_AIR);
}

/* A stem on farmland, grass round it. */
static void lay(int x, int z, int stem)
{
    int dx, dz;

    for (dz = -2; dz <= 2; dz++)
        for (dx = -2; dx <= 2; dx++)
            world_set(&s_w, x + dx, L, z + dz, BLOCK_GRASS);
    world_set(&s_w, x, L, z, BLOCK_FARMLAND);
    world_set(&s_w, x, L + 1, z, stem);
}

static int fruit_beside(int x, int z, int fruit)
{
    return (world_get(&s_w, x + 1, L + 1, z) == fruit) + (world_get(&s_w, x - 1, L + 1, z) == fruit) +
           (world_get(&s_w, x, L + 1, z + 1) == fruit) + (world_get(&s_w, x, L + 1, z - 1) == fruit);
}

static void direct(void)
{
    int at[3] = { -1, -1, -1 };

    test_world_cleared(&s_w);
    lay(0, 0, BLOCK_PUMPKIN_STEM);
    CHECK_EQ_INT(melon_grow(&s_w, 0, L + 1, 0, 0, at), 1); /* a stage on */
    CHECK_EQ_INT(world_get(&s_w, 0, L + 1, 0), BLOCK_PUMPKIN_STEM + 1);
    CHECK_EQ_INT(at[0] == 0 && at[1] == L + 1 && at[2] == 0, 1);
    CHECK_EQ_INT(fruit_beside(0, 0, BLOCK_PUMPKIN), 0);
    world_set(&s_w, 0, L + 1, 0, BLOCK_PUMPKIN_STEM + 3);
    CHECK_EQ_INT(melon_grow(&s_w, 0, L + 1, 0, 2, at), 1); /* full grown: a pumpkin beside it */
    CHECK_EQ_INT(fruit_beside(0, 0, BLOCK_PUMPKIN), 1);
    CHECK_EQ_INT(world_get(&s_w, at[0], at[1], at[2]), BLOCK_PUMPKIN);
    CHECK_EQ_INT(world_get(&s_w, 0, L + 1, 0), BLOCK_PUMPKIN_STEM + 3); /* the stem stays */
    CHECK_EQ_INT(melon_grow(&s_w, 0, L + 1, 0, 1, at), 0); /* one of its kind beside it: no second */
    CHECK_EQ_INT(fruit_beside(0, 0, BLOCK_PUMPKIN), 1);
    /* a melon is no reason for a pumpkin stem to wait, and a melon stem makes melons */
    lay(10, 10, BLOCK_MELON_STEM + 3);
    CHECK_EQ_INT(melon_grow(&s_w, 10, L + 1, 10, 3, at), 1);
    CHECK_EQ_INT(fruit_beside(10, 10, BLOCK_MELON), 1);
    CHECK_EQ_INT(fruit_beside(10, 10, BLOCK_PUMPKIN), 0);
    /* boxed in: nowhere to set it */
    lay(20, 20, BLOCK_MELON_STEM + 3);
    world_set(&s_w, 21, L + 1, 20, BLOCK_STONE);
    world_set(&s_w, 19, L + 1, 20, BLOCK_STONE);
    world_set(&s_w, 20, L + 1, 21, BLOCK_STONE);
    world_set(&s_w, 20, L + 1, 19, BLOCK_STONE);
    CHECK_EQ_INT(melon_grow(&s_w, 20, L + 1, 20, 0, at), 0);
    /* over stone, no fruit either: only soil takes it */
    lay(30, 30, BLOCK_MELON_STEM + 3);
    world_set(&s_w, 31, L, 30, BLOCK_STONE);
    world_set(&s_w, 29, L, 30, BLOCK_STONE);
    world_set(&s_w, 30, L, 31, BLOCK_STONE);
    world_set(&s_w, 30, L, 29, BLOCK_STONE);
    CHECK_EQ_INT(melon_grow(&s_w, 30, L + 1, 30, 0, at), 0);
}

/* Stems growing by farm_grow(): returns how many calls changed a block. */
static int run(FarmClock *f, float seconds)
{
    int frames = (int)(seconds * 30.0f), k, grew = 0, at[3];

    for (k = 0; k < frames; k++)
        grew += farm_grow(f, &s_w, 0, 0, FRAME, at);
    return grew;
}

static int stage_sum(int x0, int z0, int n)
{
    int x, z, s = 0;

    for (z = z0; z < z0 + n * 4; z += 4)
        for (x = x0; x < x0 + n * 4; x += 4)
            s += block_is_stem(world_get(&s_w, x, L + 1, z)) ? block_stem_stage(world_get(&s_w, x, L + 1, z)) + 1 : 0;
    return s;
}

static void growing(void)
{
    FarmClock f;
    int i, x, z, stems = 0, ripe = 0, fruit = 0, bad = 0;

    test_world_cleared(&s_w);
    farm_clock_init(&f, 777);
    f.rain = true;
    for (i = 0; i < 9; i++)
        lay(i % 3 * 4 - 4, i / 3 * 4 - 4, i % 2 ? BLOCK_MELON_STEM : BLOCK_PUMPKIN_STEM);
    run(&f, (float)FARM_STAGE_SECONDS * 12.0f);
    for (z = -4; z <= 4; z += 4)
        for (x = -4; x <= 4; x += 4) {
            int b = world_get(&s_w, x, L + 1, z), k = (block_is_stem(b) ? melon_fruit_of(b) : -1);

            stems += block_is_stem(b);
            ripe += block_is_stem(b) && block_stem_stage(b) == STEM_STAGES - 1;
            fruit += fruit_beside(x, z, k);
            bad += fruit_beside(x, z, k) > 1; /* never two beside one stem */
        }
    CHECK_EQ_INT(stems, 9);
    CHECK_EQ_INT(ripe >= 8, 1);
    CHECK_EQ_INT(fruit >= 7, 1);
    CHECK_EQ_INT(bad, 0);
    /* dry: the same time brings a stem on less far than rain's */
    test_world_cleared(&s_w);
    farm_clock_init(&f, 777);
    for (i = 0; i < 9; i++)
        lay(i % 3 * 4 - 4, i / 3 * 4 - 4, BLOCK_PUMPKIN_STEM);
    run(&f, (float)FARM_STAGE_SECONDS * 2.0f);
    i = stage_sum(-4, -4, 3);
    test_world_cleared(&s_w);
    farm_clock_init(&f, 777);
    f.rain = true;
    {
        int j;

        for (j = 0; j < 9; j++)
            lay(j % 3 * 4 - 4, j / 3 * 4 - 4, BLOCK_PUMPKIN_STEM);
    }
    run(&f, (float)FARM_STAGE_SECONDS * 2.0f);
    CHECK_EQ_INT(i > 9 && i < stage_sum(-4, -4, 3), 1);
    /* off farmland a stem does not grow */
    test_world_cleared(&s_w);
    farm_clock_init(&f, 777);
    f.rain = true;
    lay(0, 0, BLOCK_PUMPKIN_STEM);
    world_set(&s_w, 0, L, 0, BLOCK_GRASS);
    run(&f, (float)FARM_STAGE_SECONDS * 8.0f);
    CHECK_EQ_INT(world_get(&s_w, 0, L + 1, 0), BLOCK_PUMPKIN_STEM);
}

static void drops(void)
{
    int i, lo = 99, hi = 0;

    for (i = 0; i < 400; i++) {
        int n = melon_slices(2026, i, 70, 3 * i), m = melon_seed_count(2026, i, 70, 3 * i);

        lo = n < lo ? n : lo;
        hi = n > hi ? n : hi;
        CHECK_EQ_INT(m >= 1 && m <= MELON_SEEDS_MAX, 1);
    }
    CHECK_EQ_INT(lo, MELON_SLICES_MIN);
    CHECK_EQ_INT(hi, MELON_SLICES_MAX);
    dropped_init(&s_d);
    CHECK_EQ_INT(use_broke(&s_d, &k_surv, 5, 1, L, 1, BLOCK_MELON, BLOCK_AIR, BLOCK_AIR) >= 2, 1); /* slices and seeds */
    CHECK_EQ_INT(dropped_live(&s_d) >= 2, 1);
    {
        int k, slices = 0, seedn = 0;

        for (k = 0; k < DROPPED_MAX; k++) {
            slices += s_d.d[k].live && s_d.d[k].id == ITEM_MELON_SLICE ? s_d.d[k].count : 0;
            seedn += s_d.d[k].live && s_d.d[k].id == ITEM_MELON_SEEDS ? s_d.d[k].count : 0;
        }
        CHECK_EQ_INT(slices, melon_slices(5, 1, L, 1)); /* use_broke's seed argument = 5 */
        CHECK_EQ_INT(seedn, melon_seed_count(5, 1, L, 1));
    }
    dropped_init(&s_d);
    CHECK_EQ_INT(use_broke(&s_d, &k_surv, 5, 1, L, 1, BLOCK_PUMPKIN, BLOCK_AIR, BLOCK_AIR), 1); /* the block, no seeds */
    dropped_init(&s_d);
    CHECK_EQ_INT(use_broke(&s_d, &k_surv, 5, 1, L, 1, BLOCK_FARMLAND, BLOCK_MELON_STEM + 1, BLOCK_AIR) >= 1, 1); /* a stem above: its seeds */
}

static void crafting(void)
{
    int grid[CRAFT_CELLS] = { BLOCK_PUMPKIN, 0, 0, BLOCK_PUMPKIN, 0, 0, 0, 0, 0 };
    int one[CRAFT_CELLS] = { BLOCK_PUMPKIN, 0, 0, 0, 0, 0, 0, 0, 0 };
    const Recipe *r = recipe_match(grid);

    CHECK_EQ_INT(r != NULL && r->out == ITEM_PUMPKIN_SEEDS && r->n == 8, 1);
    r = recipe_match(one);
    CHECK_EQ_INT(r != NULL && r->out == BLOCK_CARVED_PUMPKIN, 1); /* the old recipe stays */
}

/* The generator: pumpkin patches on grass, here and there, never everywhere. */
#define SIDE 10
#define LO (-5)
static Chunk s_ch[SIDE][SIDE];

static void generated(void)
{
    static const uint32_t seeds[6] = { 1u, 2026u, 12345u, 7u, 99u, 31337u };
    int s, cx, cz, x, y, z, pumpkins = 0, melons = 0, bad = 0, patchless = 0;

    for (s = 0; s < 6; s++) {
        for (cz = 0; cz < SIDE; cz++)
            for (cx = 0; cx < SIDE; cx++)
                world_gen_chunk(&s_ch[cz][cx], seeds[s], cx + LO, cz + LO);
        for (cz = 1; cz < SIDE - 1; cz++)
            for (cx = 1; cx < SIDE - 1; cx++)
                for (z = 0; z < 16; z++)
                    for (x = 0; x < 16; x++)
                        for (y = 1; y < WORLD_HEIGHT - 1; y++) {
                            int b = s_ch[cz][cx].blocks[y][z][x];

                            if (b != BLOCK_PUMPKIN && b != BLOCK_MELON)
                                continue;
                            pumpkins += b == BLOCK_PUMPKIN;
                            melons += b == BLOCK_MELON;
                            bad += s_ch[cz][cx].blocks[y - 1][z][x] != BLOCK_GRASS;
                        }
    }
    patchless = pumpkins + melons;
    CHECK_EQ_INT(pumpkins > 0, 1);
    CHECK_EQ_INT(melons > 0, 1);
    CHECK_EQ_INT(bad, 0);
    CHECK_EQ_INT(patchless < 6 * 64, 1); /* rare: under one a chunk on average */
    (void)melons;
}

void test_melon(void)
{
    ids();
    pictures();
    tops();
    planting();
    direct();
    growing();
    drops();
    crafting();
    generated();
}
