#include "test.h"

#include <string.h>

#include "block.h"
#include "circ.h"
#include "circuit.h"
#include "dye.h"
#include "item.h"
#include "ores.h"
#include "recipe.h"
#include "save.h"
#include "shape_world.h"
#include "tool.h"

/* circ- group (row 9-20): circuits saved and loaded (a lever's, dust's and
 * a lamp's power kept, a button saved pressed let go), the red ore deep in
 * the ground, the drops and the recipes. */

#define L 10

static World s_w;
static Circuits s_c;
static uint8_t s_file[SAVE_CHUNK_FILE_MAX]; /* chunk (0, 0) as saved, in the real format */
static size_t s_len;

static bool mem_load(void *ctx, Chunk *c, int cx, int cz)
{
    (void)ctx;
    if (cx != 0 || cz != 0 || s_len == 0)
        return false;
    return save_chunk_unpack(s_file, (long)s_len, cx, cz, c);
}

static bool mem_save(void *ctx, const Chunk *c, int cx, int cz)
{
    (void)ctx;
    if (cx == 0 && cz == 0)
        s_len = save_chunk_pack(c, cx, cz, s_file);
    return true;
}

static const WorldStore k_store = { mem_load, mem_save, NULL };

static void ticks(int n)
{
    while (n-- > 0)
        circuit_update(&s_c, &s_w, CIRC_TICK);
}

static int state(int x, int z)
{
    return world_shape_state(&s_w, x, L + 1, z);
}

static void put(int x, int z, int b, int st)
{
    world_set_shape(&s_w, x, L + 1, z, b, st);
}

/* Chunk (0, 0): a stone floor, then source at x = 1, dust x = 2 .. 5, a
 * lamp at 6 (z = 1). */
static void build(int source, int st)
{
    int x, z;

    test_world_cleared(&s_w);
    world_set_store(&s_w, &k_store);
    s_len = 0;
    for (z = 0; z < CHUNK_SIZE; z++)
        for (x = 0; x < CHUNK_SIZE; x++)
            world_set(&s_w, x, L, z, BLOCK_STONE);
    circuit_attach(&s_c, &s_w);
    put(1, 1, source, st);
    for (x = 2; x <= 5; x++)
        put(x, 1, BLOCK_RED_DUST, 0);
    put(6, 1, BLOCK_LAMP, 0);
}

/* The game started again: a new world and new circuits, chunk (0, 0)
 * loaded from the store. */
static void restart(void)
{
    world_unload(&s_w, 0, 0);
    CHECK_EQ_INT(s_len > 0, 1);
    world_release(&s_w);
    world_init(&s_w, 0u);
    world_set_store(&s_w, &k_store);
    circuit_attach(&s_c, &s_w);
    world_load(&s_w, 0, 0);
}

static void power_saved(void)
{
    int x;

    build(BLOCK_LEVER, CIRC_ON);
    ticks(5);
    CHECK_EQ_INT(state(5, 1), 12);
    CHECK_EQ_INT(world_get(&s_w, 6, L + 1, 1), BLOCK_LAMP_LIT);
    restart();
    for (x = 2; x <= 5; x++) /* kept as saved, before any tick */
        CHECK_EQ_INT(state(x, 1), 17 - x);
    CHECK_EQ_INT(world_get(&s_w, 6, L + 1, 1), BLOCK_LAMP_LIT);
    CHECK_EQ_INT(state(1, 1), CIRC_ON);
    ticks(5);
    CHECK_EQ_INT(state(5, 1), 12); /* and still right */
    CHECK_EQ_INT(world_get(&s_w, 6, L + 1, 1), BLOCK_LAMP_LIT);
    circuit_use(&s_w, 1, L + 1, 1); /* the loaded circuit still runs */
    ticks(5);
    CHECK_EQ_INT(state(2, 1), 0);
    CHECK_EQ_INT(world_get(&s_w, 6, L + 1, 1), BLOCK_LAMP);
}

/* A button saved pressed (the game left mid-pulse) is let go once loaded,
 * the power it gave going with it: worked out again on load. */
static void power_reloaded(void)
{
    build(BLOCK_BUTTON, 0);
    ticks(3);
    circuit_use(&s_w, 1, L + 1, 1);
    ticks(3);
    CHECK_EQ_INT(state(1, 1), CIRC_ON);
    CHECK_EQ_INT(world_get(&s_w, 6, L + 1, 1), BLOCK_LAMP_LIT);
    restart();
    CHECK_EQ_INT(state(1, 1), CIRC_ON); /* saved pressed */
    ticks(CIRC_BUTTON_TICKS + 6);
    CHECK_EQ_INT(state(1, 1), 0);
    CHECK_EQ_INT(state(2, 1), 0);
    CHECK_EQ_INT(world_get(&s_w, 6, L + 1, 1), BLOCK_LAMP);
}

/* Red ore lies only at the bottom, up to ORE_RED_MAX, like diamond. */
static void ore_deep(void)
{
    int x, y, z, low = 0, high = 0;

    test_world_small(&s_w, 2026u);
    for (z = SMALL_MIN * CHUNK_SIZE; z < (SMALL_MIN + SMALL_CHUNKS) * CHUNK_SIZE; z++)
        for (x = SMALL_MIN * CHUNK_SIZE; x < (SMALL_MIN + SMALL_CHUNKS) * CHUNK_SIZE; x++)
            for (y = 0; y < WORLD_HEIGHT; y++)
                if (world_get(&s_w, x, y, z) == BLOCK_RED_ORE)
                    *(y <= ORE_RED_MAX ? &low : &high) += 1;
    CHECK_EQ_INT(low > 16, 1);
    CHECK_EQ_INT(high, 0);
}

static void drops(void)
{
    static const int k_parts[] = { BLOCK_RED_DUST, BLOCK_RED_TORCH, BLOCK_LEVER, BLOCK_BUTTON, BLOCK_LAMP,
                                   BLOCK_REPEATER };
    int i, n4 = 0, n5 = 0;

    CHECK_EQ_INT(item_drop_of(BLOCK_RED_ORE), BLOCK_RED_DUST);
    for (i = 0; i < 64; i++) {
        int n = dye_drop_count(2026u, i, 5, -i, BLOCK_RED_ORE);

        n4 += n == 4;
        n5 += n == 5;
        CHECK_EQ_INT(n, dye_drop_count(2026u, i, 5, -i, BLOCK_RED_ORE)); /* the same each time */
    }
    CHECK_EQ_INT(n4 + n5, 64);
    CHECK_EQ_INT(n4 > 0 && n5 > 0, 1);
    CHECK_EQ_INT(tool_needed(BLOCK_RED_ORE), 1);
    CHECK_EQ_INT(tool_tier_needed(BLOCK_RED_ORE), 2); /* stone or better, as Minecraft's */
    for (i = 0; i < (int)(sizeof k_parts / sizeof k_parts[0]); i++) {
        CHECK_EQ_INT(item_drop_of(k_parts[i]), k_parts[i]);
        CHECK_EQ_INT(dye_drop_count(2026u, 0, 5, 0, k_parts[i]), 1);
    }
    CHECK_EQ_INT(item_drop_of(BLOCK_LAMP_LIT), BLOCK_LAMP); /* a lit lamp, an unlit one */
}

/* What grid makes: recipe_match()'s out, or -1. */
static int makes(int w, int h, const int *cells)
{
    int grid[CRAFT_CELLS], x, y;
    const Recipe *r;

    for (x = 0; x < CRAFT_CELLS; x++)
        grid[x] = BLOCK_AIR;
    for (y = 0; y < h; y++)
        for (x = 0; x < w; x++)
            grid[y * CRAFT_SIDE + x] = cells[y * w + x];
    r = recipe_match(grid);
    return r ? r->out : -1;
}

static void recipes(void)
{
    const int torch[] = { BLOCK_RED_DUST, ITEM_STICK };
    const int lever[] = { ITEM_STICK, BLOCK_COBBLESTONE };
    const int button[] = { BLOCK_STONE };
    const int lamp[] = { BLOCK_AIR, BLOCK_RED_DUST, BLOCK_AIR, BLOCK_RED_DUST, BLOCK_TORCH,
                         BLOCK_RED_DUST, BLOCK_AIR, BLOCK_RED_DUST, BLOCK_AIR };
    const int rep[] = { BLOCK_RED_TORCH, BLOCK_RED_DUST, BLOCK_RED_TORCH, BLOCK_STONE, BLOCK_STONE, BLOCK_STONE };
    const int wrong[] = { BLOCK_RED_TORCH, BLOCK_RED_DUST, BLOCK_RED_TORCH, BLOCK_DIRT, BLOCK_STONE, BLOCK_STONE };

    CHECK_EQ_INT(makes(1, 2, torch), BLOCK_RED_TORCH);
    CHECK_EQ_INT(makes(1, 2, lever), BLOCK_LEVER);
    CHECK_EQ_INT(makes(1, 1, button), BLOCK_BUTTON);
    CHECK_EQ_INT(makes(3, 3, lamp), BLOCK_LAMP);
    CHECK_EQ_INT(makes(3, 2, rep), BLOCK_REPEATER);
    CHECK_EQ_INT(makes(3, 2, wrong), -1);
    CHECK_EQ_INT(recipe_blk_at(recipe_blk_count() - 1)->out, BLOCK_REPEATER); /* the circ- group last */
}

void test_circuit_save(void)
{
    power_saved();
    power_reloaded();
    ore_deep();
    drops();
    recipes();
    world_release(&s_w);
}
