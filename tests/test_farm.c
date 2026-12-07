#include <math.h>
#include <string.h>

#include "block.h"
#include "blocktex.h"
#include "dropped.h"
#include "farm.h"
#include "gamemode.h"
#include "item.h"
#include "picker.h"
#include "place.h"
#include "player.h"
#include "recipe.h"
#include "test.h"
#include "tool.h"
#include "use.h"
#include "world.h"

/* Row 6-03: farming. Farmland, wheat in four stages, seeds, wheat, bread
 * and the hoes: their ids, pictures, recipes and drops (6-03a). */

#define L 64 /* the height the scenes stand at */

static World s_w;
static const GameRules k_survival = { GAMEMODE_SURVIVAL, DEATH_NORMAL };
static uint32_t s_atlas[BLOCKTEX_TEXELS];

/* Texel (x, y) of a tile, y from the top of the tile. */
static uint32_t texel(int tile, int x, int y)
{
    int tx = (tile % BLOCKTEX_PER_ROW) * BLOCKTEX_TILE;
    int ty = (tile / BLOCKTEX_PER_ROW) * BLOCKTEX_TILE;

    return s_atlas[(ty + y) * BLOCKTEX_SIZE + tx + x];
}

/* Row 6-03a: farmland is a solid block, dirt but for its top; wheat is a
 * plant and a crop, four stages, each its own picture; the picker hands
 * out farmland but no wheat. */
static void test_farm_blocks(void)
{
    int b, i, k, crops = 0, farmland = 0;

    CHECK_EQ_INT(BLOCK_FARMLAND, BLOCK_BED_END + 1); /* after every older id: saves keep */
    CHECK_EQ_INT(BLOCK_WHEAT_RIPE, BLOCK_WHEAT + 3);
    CHECK_EQ_INT(BLOCK_RAIL, BLOCK_WHEAT_RIPE + 1); /* row 6-06: the rails after the wheat */
    CHECK_EQ_INT(BLOCK_COUNT <= 256, 1); /* overnight 11-30: ids, a chunk's byte */
    CHECK_EQ_INT(block_solid(BLOCK_FARMLAND) && block_opaque(BLOCK_FARMLAND), 1);
    CHECK_EQ_INT(block_is_plant(BLOCK_FARMLAND) || block_is_crop(BLOCK_FARMLAND), 0);
    CHECK_EQ_INT(block_face_tile(BLOCK_FARMLAND, FACE_POS_Y), TILE_FARMLAND);
    for (k = 0; k < FACE_COUNT; k++)
        if (k != FACE_POS_Y)
            CHECK_EQ_INT(block_face_tile(BLOCK_FARMLAND, k), TILE_DIRT);
    for (b = -2; b < BLOCK_COUNT + 3; b++)
        crops += block_is_crop(b);
    CHECK_EQ_INT(crops, 4 + 8 + 6); /* the wheat, mel-: the eight stems, PLAY-7: carrots and potatoes */
    for (k = 0; k < 4; k++) {
        b = BLOCK_WHEAT + k;
        CHECK_EQ_INT(block_is_plant(b) && block_is_crop(b), 1);
        CHECK_EQ_INT(block_solid(b) || block_opaque(b), 0);
        CHECK_EQ_INT(block_face_tile(b, FACE_POS_X), TILE_WHEAT_0 + k);
    }
    CHECK_EQ_INT(block_is_crop(BLOCK_SHORT_GRASS) || block_is_crop(BLOCK_DEAD_BUSH), 0);
    CHECK_EQ_INT(block_is_plant(BLOCK_SHORT_GRASS) && block_is_plant(BLOCK_DEAD_BUSH), 1);
    CHECK_EQ_INT(block_is_plant(BLOCK_BED_END), 0);
    for (i = 0; i < picker_count(); i++) {
        crops += block_is_crop(picker_block(i)) * 100;
        farmland += picker_block(i) == BLOCK_FARMLAND;
    }
    CHECK_EQ_INT(crops, 4 + 8 + 6); /* the wheat, mel-: the eight stems, PLAY-7: carrots and potatoes */
    CHECK_EQ_INT(farmland, 1);
}

/* Row 6-03a: the new items, their icons and what they do. */
static void test_farm_items(void)
{
    static const int ids[5] = { ITEM_SEEDS, ITEM_WHEAT, ITEM_BREAD, ITEM_WOOD_HOE, ITEM_STONE_HOE };
    static const int tiles[5] = { TILE_SEEDS, TILE_WHEAT, TILE_BREAD, TILE_WOOD_HOE, TILE_STONE_HOE };
    int k;

    CHECK_EQ_INT(ITEM_SEEDS, ITEM_COOKED_CHICKEN + 1); /* after every older id: saves keep */
    CHECK_EQ_INT(ITEM_BOAT, ITEM_STONE_HOE + 1); /* row 6-06's after these */
    CHECK_EQ_INT(ITEM_END < ITEM_ID_BAD, 1); /* a slot is 16 bits in world.dat (overnight 11-30: ids) */
    for (k = 0; k < 5; k++) {
        CHECK_EQ_INT(item_is(ids[k]) && item_slot_ok(ids[k]), 1);
        CHECK_EQ_INT(item_tile(ids[k]), tiles[k]);
    }
    CHECK_EQ_INT(item_food(ITEM_BREAD), ITEM_BREAD_FOOD);
    CHECK_EQ_INT(item_food(ITEM_SEEDS) + item_food(ITEM_WHEAT) + item_food(ITEM_WOOD_HOE), 0);
    CHECK_EQ_INT(tool_is(ITEM_WOOD_HOE) && tool_is(ITEM_STONE_HOE), 1);
    CHECK_EQ_INT(tool_is(ITEM_SEEDS) || tool_is(ITEM_WHEAT) || tool_is(ITEM_BREAD), 0);
    CHECK_EQ_INT(tool_kind(ITEM_WOOD_HOE), TOOL_HOE);
    CHECK_EQ_INT(tool_kind(ITEM_STONE_HOE), TOOL_HOE);
    CHECK_EQ_INT(tool_uses(ITEM_WOOD_HOE), TOOL_WOOD_USES);
    CHECK_EQ_INT(tool_uses(ITEM_STONE_HOE), TOOL_STONE_USES);
    CHECK_EQ_INT(item_count_max(ITEM_STONE_HOE), TOOL_STONE_USES);
    CHECK_EQ_INT(item_count_max(ITEM_SEEDS), STACK_MAX);
    CHECK_EQ_INT(tool_speed(ITEM_WOOD_HOE), TOOL_WOOD_SPEED);
    /* A hoe digs nothing faster: no block wants one. */
    for (k = 0; k < BLOCK_COUNT; k++)
        CHECK_EQ_INT(tool_wants(k) == TOOL_HOE, 0);
}

/* The grid with shape (w by h, row by row) put at its top left. */
static const Recipe *made(int w, int h, const int *shape)
{
    int grid[CRAFT_CELLS], x, y;

    for (x = 0; x < CRAFT_CELLS; x++)
        grid[x] = BLOCK_AIR;
    for (y = 0; y < h; y++)
        for (x = 0; x < w; x++)
            grid[y * CRAFT_SIDE + x] = shape[y * w + x];
    return recipe_match(grid);
}

/* Row 6-03a: hoes and bread at the crafting grid. */
static void test_farm_recipes(void)
{
    const int P = BLOCK_PLANKS, C = BLOCK_COBBLESTONE, S = ITEM_STICK, N = BLOCK_AIR, W = ITEM_WHEAT;
    const int hoe[6] = { P, P, N, S, N, S }, hoe_l[6] = { P, P, S, N, S, N };
    const int stone_hoe[6] = { C, C, N, S, N, S }, axe[6] = { P, P, P, S, N, S };
    const int loaf[3] = { W, W, W }, two[2] = { W, W };
    const Recipe *r;

    r = made(2, 3, hoe);
    CHECK_EQ_INT(r != NULL && r->out == ITEM_WOOD_HOE && r->n == TOOL_WOOD_USES, 1);
    r = made(2, 3, hoe_l); /* either way round */
    CHECK_EQ_INT(r != NULL && r->out == ITEM_WOOD_HOE, 1);
    r = made(2, 3, stone_hoe);
    CHECK_EQ_INT(r != NULL && r->out == ITEM_STONE_HOE && r->n == TOOL_STONE_USES, 1);
    r = made(2, 3, axe); /* the axe still the axe */
    CHECK_EQ_INT(r != NULL && r->out == ITEM_WOOD_AXE, 1);
    r = made(3, 1, loaf);
    CHECK_EQ_INT(r != NULL && r->out == ITEM_BREAD && r->n == 1, 1);
    CHECK_EQ_INT(made(2, 1, two) == NULL, 1);
    CHECK_EQ_INT(made(1, 3, loaf) == NULL, 1); /* a column of wheat is nothing */
}

/* Row 6-03a: seeds from short grass (one in eight) and wheat; farmland
 * gives dirt back. */
static void test_farm_drops(void)
{
    Dropped d;
    int x, z, n, lo = 99, hi = 0, seen[FARM_RIPE_SEEDS_MAX + 2] = { 0 }, k, wheat, seeds;

    CHECK_EQ_INT(item_drop_of(BLOCK_FARMLAND), BLOCK_DIRT);
    for (k = 0; k < 3; k++)
        CHECK_EQ_INT(item_drop_of(BLOCK_WHEAT + k), ITEM_SEEDS);
    CHECK_EQ_INT(item_drop_of(BLOCK_WHEAT_RIPE), ITEM_WHEAT);
    CHECK_EQ_INT(item_drop_of(BLOCK_SHORT_GRASS), BLOCK_AIR);
    n = 0;
    for (x = 0; x < 64; x++)
        for (z = 0; z < 64; z++) {
            int s = farm_seeds(2026u, x, L, z, BLOCK_SHORT_GRASS), r = farm_seeds(2026u, x, L, z, BLOCK_WHEAT_RIPE);

            CHECK_EQ_INT(s == 0 || s == 1, 1);
            n += s;
            lo = r < lo ? r : lo;
            hi = r > hi ? r : hi;
            seen[r < 0 ? 0 : r > FARM_RIPE_SEEDS_MAX ? FARM_RIPE_SEEDS_MAX + 1 : r]++;
            CHECK_EQ_INT(farm_seeds(2026u, x, L, z, BLOCK_WHEAT + 2) + farm_seeds(2026u, x, L, z, BLOCK_FERN) +
                             farm_seeds(2026u, x, L, z, BLOCK_GRASS), 0);
        }
    CHECK_EQ_INT(n > 4096 / FARM_GRASS_SEEDS * 8 / 10 && n < 4096 / FARM_GRASS_SEEDS * 12 / 10, 1);
    CHECK_EQ_INT(lo, 1);
    CHECK_EQ_INT(hi, FARM_RIPE_SEEDS_MAX);
    for (k = 1; k <= FARM_RIPE_SEEDS_MAX; k++)
        CHECK_EQ_INT(seen[k] > 4096 / FARM_RIPE_SEEDS_MAX * 8 / 10, 1);
    CHECK_EQ_INT(farm_seeds(2026u, 5, L, 7, BLOCK_WHEAT_RIPE), farm_seeds(2026u, 5, L, 7, BLOCK_WHEAT_RIPE));

    /* Broken: ripe wheat, wheat and its seeds; farmland with ripe wheat on
     * it, dirt and the wheat's, from the cell above; unripe, one seed. */
    dropped_init(&d);
    use_broke(&d, &k_survival, 2026u, 5, L, 7, BLOCK_WHEAT_RIPE, BLOCK_AIR, BLOCK_AIR);
    use_broke(&d, &k_survival, 2026u, 9, L - 1, 7, BLOCK_FARMLAND, BLOCK_WHEAT_RIPE, BLOCK_AIR);
    use_broke(&d, &k_survival, 2026u, 12, L, 7, BLOCK_WHEAT + 1, BLOCK_AIR, BLOCK_AIR);
    wheat = seeds = 0;
    for (k = 0; k < DROPPED_MAX; k++)
        if (d.d[k].live) {
            wheat += d.d[k].id == ITEM_WHEAT ? d.d[k].count : 0;
            seeds += d.d[k].id == ITEM_SEEDS ? d.d[k].count : 0;
            CHECK_EQ_INT(d.d[k].id == BLOCK_DIRT && d.d[k].y >= (float)L, 0); /* dirt from its own cell */
            if (d.d[k].id == ITEM_WHEAT)
                CHECK_EQ_INT(d.d[k].y >= (float)L, 1);
        }
    CHECK_EQ_INT(wheat, 2);
    CHECK_EQ_INT(seeds, farm_seeds(2026u, 5, L, 7, BLOCK_WHEAT_RIPE) + farm_seeds(2026u, 9, L, 7, BLOCK_WHEAT_RIPE) + 1);

    /* Creative: nothing. */
    {
        const GameRules creative = { GAMEMODE_CREATIVE, DEATH_NORMAL };

        dropped_init(&d);
        CHECK_EQ_INT(use_broke(&d, &creative, 2026u, 5, L, 7, BLOCK_WHEAT_RIPE, BLOCK_AIR, BLOCK_AIR), 0);
    }
}

/* Row 6-03a: a block aimed at wheat goes beside it (short grass it
 * replaces, as before); breaking the farmland takes the wheat. */
static void test_farm_place(void)
{
    Player far = { 30.5f, (float)L, 30.5f, 0.0f, true };
    RayHit at_wheat = { 4, L, 4, FACE_POS_X, 1.0f }, at_grass = { 8, L, 4, FACE_POS_X, 1.0f };
    int x, y, z;

    test_world_cleared(&s_w);
    for (x = 0; x < 12; x++)
        world_set(&s_w, x, L - 1, 4, BLOCK_FARMLAND);
    world_set(&s_w, 4, L, 4, BLOCK_WHEAT + 2);
    world_set(&s_w, 8, L, 4, BLOCK_SHORT_GRASS);
    CHECK_EQ_INT(place_block(&s_w, &far, &at_wheat, BLOCK_DIRT, &x, &y, &z), 1);
    CHECK_EQ_INT(world_get(&s_w, 4, L, 4), BLOCK_WHEAT + 2);
    CHECK_EQ_INT(world_get(&s_w, 5, L, 4), BLOCK_DIRT);
    CHECK_EQ_INT(place_block(&s_w, &far, &at_grass, BLOCK_DIRT, &x, &y, &z), 1);
    CHECK_EQ_INT(world_get(&s_w, 8, L, 4), BLOCK_DIRT);
    CHECK_EQ_INT(world_break(&s_w, 4, L - 1, 4), 1);
    CHECK_EQ_INT(world_get(&s_w, 4, L, 4), BLOCK_AIR);
}

/* Row 6-03a: the pictures. Farmland earth brown and wholly solid; wheat
 * cut out round its stalks, taller each stage, green young and gold ripe;
 * the icons cut out round them, the hoes' heads where a hoe's would be. */
static void test_farm_art(void)
{
    int t, x, y, k, solid[4] = { 0 }, top[4], clear, gold = 0, green = 0;

    blocktex_build(s_atlas);
    for (y = 0; y < BLOCKTEX_TILE; y++)
        for (x = 0; x < BLOCKTEX_TILE; x++) {
            uint32_t c = texel(TILE_FARMLAND, x, y);

            CHECK_EQ_INT((int)(c & 0xFF), 0xFF);
            CHECK_EQ_INT((c >> 24) > ((c >> 16) & 0xFF) && ((c >> 16) & 0xFF) > ((c >> 8) & 0xFF), 1);
        }
    for (k = 0; k < 4; k++) {
        top[k] = BLOCKTEX_TILE;
        for (y = 0; y < BLOCKTEX_TILE; y++)
            for (x = 0; x < BLOCKTEX_TILE; x++) {
                uint32_t c = texel(TILE_WHEAT_0 + k, x, y);

                CHECK_EQ_INT((c & 0xFF) == 0 || (c & 0xFF) == 0xFF, 1);
                if (c & 0xFF) {
                    solid[k]++;
                    top[k] = y < top[k] ? y : top[k];
                    if (k == 0)
                        green += ((c >> 16) & 0xFF) > (c >> 24);
                    if (k == 3)
                        gold += (c >> 24) > ((c >> 16) & 0xFF) && (c >> 24) > ((c >> 8) & 0xFF) + 60; /* red over green: gold, not green */
                }
            }
        if (k > 0)
            CHECK_EQ_INT(solid[k] > solid[k - 1] && top[k] < top[k - 1], 1);
    }
    CHECK_EQ_INT(green, solid[0]);
    CHECK_EQ_INT(gold, solid[3]);
    for (t = TILE_SEEDS; t <= TILE_STONE_HOE; t++) {
        int seen = 0;

        clear = 0;
        for (y = 0; y < BLOCKTEX_TILE; y++)
            for (x = 0; x < BLOCKTEX_TILE; x++) {
                uint32_t c = texel(t, x, y);

                clear += (c & 0xFF) == 0;
                seen += (c & 0xFF) == 0xFF;
                CHECK_EQ_INT(c == 0xFF00FFFFu, 0);
            }
        CHECK_EQ_INT(clear > 40 && seen > 10, 1);
    }
    /* A hoe's head: up at the handle's top end, out to the upper left. */
    CHECK_EQ_INT((int)(texel(TILE_STONE_HOE, 9, 3) & 0xFF), 0xFF);
    CHECK_EQ_INT((int)(texel(TILE_STONE_HOE, 14, 8) & 0xFF), 0);
    CHECK_EQ_INT(memcmp(&s_atlas[0], &s_atlas[0], 4), 0);
}

void test_farm(void)
{
    test_farm_blocks();
    test_farm_items();
    test_farm_recipes();
    test_farm_drops();
    test_farm_place();
    test_farm_art();
}
