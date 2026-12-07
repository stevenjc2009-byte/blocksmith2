#include <string.h>

#include "block.h"
#include "blocktex.h"
#include "blocktex_internal.h"
#include "breed.h"
#include "dropped.h"
#include "gamemode.h"
#include "hotbar.h"
#include "item.h"
#include "recipe.h"
#include "shears.h"
#include "test.h"
#include "test_v040.h"
#include "tool.h"
#include "use.h"

/* ITM-1: shears made, worn, cutting leaves, grass and vines whole, and
 * taking a sheep's wool without killing it. */

static const GameRules k_survival = { GAMEMODE_SURVIVAL, DEATH_NORMAL };
static Dropped s_d;

/* How many of id lie in s_d. */
static int count_of(int id)
{
    int k, n = 0;

    for (k = 0; k < DROPPED_MAX; k++)
        n += s_d.d[k].live && s_d.d[k].id == id ? s_d.d[k].count : 0;
    return n;
}

/* How many drops of anything lie in s_d. */
static int all_count(void)
{
    int k, n = 0;

    for (k = 0; k < DROPPED_MAX; k++)
        n += s_d.d[k].live ? s_d.d[k].count : 0;
    return n;
}

static void check_item(void)
{
    int grid[CRAFT_CELLS], k;
    const Recipe *r;

    CHECK_EQ_INT(ITEM_SHEARS < ITEM_END, 1);
    CHECK_EQ_INT(item_is(ITEM_SHEARS), 1);
    CHECK_EQ_INT(tool_is(ITEM_SHEARS), 1);
    CHECK_EQ_INT(tool_uses(ITEM_SHEARS), TOOL_SHEARS_USES);
    CHECK_EQ_INT(item_tile(ITEM_SHEARS), TILE_SHEARS);
    CHECK_EQ_INT(item_food(ITEM_SHEARS), 0);
    for (k = 0; k < 2; k++) { /* two ingots corner to corner, either way round */
        memset(grid, 0, sizeof grid);
        grid[k ? 1 : 0] = ITEM_IRON_INGOT;
        grid[k ? 3 : 4] = ITEM_IRON_INGOT;
        r = recipe_match(grid);
        CHECK_EQ_INT(r != NULL && r->out == ITEM_SHEARS && r->n == TOOL_SHEARS_USES, 1);
    }
    memset(grid, 0, sizeof grid);
    grid[0] = grid[1] = ITEM_IRON_INGOT; /* side by side: not shears */
    r = recipe_match(grid);
    CHECK_EQ_INT(r == NULL || r->out != ITEM_SHEARS, 1);
}

static void check_cut(void)
{
    static const int k_cut[] = { BLOCK_OAK_LEAVES, BLOCK_BIRCH_LEAVES, BLOCK_SPRUCE_LEAVES, BLOCK_DARK_OAK_LEAVES,
                                 BLOCK_JUNGLE_LEAVES, BLOCK_ACACIA_LEAVES, BLOCK_SHORT_GRASS, BLOCK_FERN,
                                 BLOCK_TALL_GRASS, BLOCK_LARGE_FERN, BLOCK_VINE };
    int k, s, whole = 0, extra = 0, bare_seeds = 0;

    for (k = 0; k < (int)(sizeof k_cut / sizeof k_cut[0]); k++) {
        CHECK_EQ_INT(shears_drop(k_cut[k], ITEM_SHEARS), k_cut[k]);
        CHECK_EQ_INT(shears_drop(k_cut[k], BLOCK_AIR), BLOCK_AIR);
        CHECK_EQ_INT(shears_drop(k_cut[k], ITEM_IRON_PICKAXE), BLOCK_AIR);
        for (s = 0; s < 40; s++) { /* sheared: itself alone, every time */
            dropped_init(&s_d);
            use_broke(&s_d, &k_survival, 1000u + (uint32_t)s, s, 64, k, k_cut[k], BLOCK_AIR, ITEM_SHEARS);
            whole += count_of(k_cut[k]) == 1;
            extra += all_count() != 1;
        }
    }
    CHECK_EQ_INT(whole, 40 * (int)(sizeof k_cut / sizeof k_cut[0]));
    CHECK_EQ_INT(extra, 0);
    CHECK_EQ_INT(shears_drop(BLOCK_STONE, ITEM_SHEARS), BLOCK_AIR);
    CHECK_EQ_INT(shears_drop(BLOCK_DANDELION, ITEM_SHEARS), BLOCK_AIR);
    for (s = 0; s < 200; s++) { /* by hand, the grass is not taken and seeds still fall */
        dropped_init(&s_d);
        use_broke(&s_d, &k_survival, 7u + (uint32_t)s, s, 64, 3, BLOCK_SHORT_GRASS, BLOCK_AIR, BLOCK_AIR);
        CHECK_EQ_INT(count_of(BLOCK_SHORT_GRASS), 0);
        bare_seeds += count_of(ITEM_SEEDS) > 0;
    }
    CHECK_EQ_INT(bare_seeds > 0, 1);
}

static void check_clip(void)
{
    Creature c;
    int n, seen[SHEARS_WOOL_MAX + 1] = { 0 };
    uint32_t roll;

    for (roll = 0; roll < 30; roll++) {
        memset(&c, 0, sizeof c);
        c.live = true;
        c.kind = CREATURE_SHEEP;
        c.farm.wool = (uint8_t)(BLOCK_WOOL_RED - BLOCK_WOOL_WHITE);
        dropped_init(&s_d);
        n = shears_clip(&s_d, &c, ITEM_SHEARS, roll);
        CHECK_EQ_INT(n >= 1 && n <= SHEARS_WOOL_MAX, 1);
        seen[n >= 1 && n <= SHEARS_WOOL_MAX ? n : 0]++;
        CHECK_EQ_INT(count_of(BLOCK_WOOL_RED), n);
        CHECK_EQ_INT(c.live && c.farm.shorn && c.harm == 0, 1); /* alive, its skin showing */
        CHECK_EQ_INT(shears_clip(&s_d, &c, ITEM_SHEARS, roll), 0); /* nothing left to take */
    }
    CHECK_EQ_INT(seen[0], 0);
    CHECK_EQ_INT(seen[1] > 0 && seen[2] > 0 && seen[3] > 0, 1);
    memset(&c, 0, sizeof c);
    c.live = true;
    c.kind = CREATURE_SHEEP;
    CHECK_EQ_INT(shears_clip(&s_d, &c, BLOCK_AIR, 0u), 0); /* by hand: no */
    CHECK_EQ_INT(c.farm.shorn, 0);
    c.farm.grow = 100.0f; /* a lamb: no */
    CHECK_EQ_INT(shears_clip(&s_d, &c, ITEM_SHEARS, 0u), 0);
    c.farm.grow = 0.0f;
    c.kind = CREATURE_COW;
    CHECK_EQ_INT(shears_clip(&s_d, &c, ITEM_SHEARS, 0u), 0);
}

/* Shears wear by one on a block they cut, not on one they don't. */
static void check_wear(void)
{
    Hotbar hb;

    hotbar_init(&hb);
    hb.block[hb.chosen] = ITEM_SHEARS;
    hb.count[hb.chosen] = TOOL_SHEARS_USES;
    use_wore(&hb, &k_survival, BLOCK_OAK_LEAVES);
    CHECK_EQ_INT(hb.count[hb.chosen], TOOL_SHEARS_USES - 1);
    use_wore(&hb, &k_survival, BLOCK_STONE);
    CHECK_EQ_INT(hb.count[hb.chosen], TOOL_SHEARS_USES - 1);
}

static void check_art(void)
{
    int x, y, clear = 0, solid = 0;

    for (y = 0; y < BLOCKTEX_TILE; y++)
        for (x = 0; x < BLOCKTEX_TILE; x++) {
            uint32_t c = blocktex_kit_texel(TILE_SHEARS, x, y);

            clear += (c & 0xFFu) == 0;
            solid += (c & 0xFFu) == 0xFFu;
        }
    CHECK_EQ_INT(clear > 100 && solid > 20 && clear + solid == BLOCKTEX_TILE * BLOCKTEX_TILE, 1);
    CHECK_EQ_INT(blocktex_kit_texel(TILE_KIT_FIRST - 1, 7, 7) | blocktex_kit_texel(TILE_KIT_END, 7, 7), 0u);
    CHECK_EQ_INT(blocktex_kit_rows_ok(), 1);
}

void test_shears(void)
{
    check_item();
    check_cut();
    check_clip();
    check_wear();
    check_art();
}
