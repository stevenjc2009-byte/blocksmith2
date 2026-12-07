#include <string.h>

#include "block.h"
#include "blocktex.h"
#include "blocktex_internal.h"
#include "crops.h"
#include "dropped.h"
#include "farm.h"
#include "furnace.h"
#include "gamemode.h"
#include "item.h"
#include "recipe.h"
#include "test.h"
#include "test_v040.h"
#include "trade.h"
#include "trade_ui.h"
#include "use.h"
#include "vill.h"
#include "world.h"

/* PLAY-7: carrots and potatoes (planted, grown, broken, eaten, baked), bone
 * meal (made from a bone, ripens a crop, grows a sapling), and the grower
 * selling the carrots and potatoes in a panel of six offers. */

#define L 64
#define FRAME (1.0f / 30.0f)

static World s_w;
static const GameRules k_survival = { GAMEMODE_SURVIVAL, DEATH_NORMAL };
static const GameRules k_creative = { GAMEMODE_CREATIVE, DEATH_NORMAL };

static void crop_ids(void)
{
    int k;

    CHECK_EQ_INT(BLOCK_COUNT <= 256, 1);
    for (k = 0; k < 3; k++) {
        CHECK_EQ_INT(crop_ripe_of(BLOCK_CARROTS + k), BLOCK_CARROTS_RIPE);
        CHECK_EQ_INT(crop_ripe_of(BLOCK_POTATOES + k), BLOCK_POTATOES_RIPE);
        CHECK_EQ_INT(crop_grows(BLOCK_CARROTS + k), k < 2);
        CHECK_EQ_INT(crop_grows(BLOCK_POTATOES + k), k < 2);
        CHECK_EQ_INT(block_is_crop(BLOCK_CARROTS + k) && block_is_plant(BLOCK_CARROTS + k), 1);
        CHECK_EQ_INT(block_is_crop(BLOCK_POTATOES + k) && block_is_plant(BLOCK_POTATOES + k), 1);
        CHECK_EQ_INT(block_solid(BLOCK_CARROTS + k) || block_solid(BLOCK_POTATOES + k), 0);
        CHECK_EQ_INT(block_face_tile(BLOCK_CARROTS + k, FACE_POS_X), TILE_CARROTS_0 + k);
        CHECK_EQ_INT(block_face_tile(BLOCK_POTATOES + k, FACE_POS_Y), TILE_POTATOES_0 + k);
    }
    for (k = 0; k < 4; k++) /* wheat keeps its four stages */
        CHECK_EQ_INT(crop_ripe_of(BLOCK_WHEAT + k), BLOCK_WHEAT_RIPE);
    CHECK_EQ_INT(crop_grows(BLOCK_WHEAT) && !crop_grows(BLOCK_WHEAT_RIPE), 1);
    CHECK_EQ_INT(crop_ripe_of(BLOCK_MELON_STEM) + crop_ripe_of(BLOCK_GRASS) + crop_ripe_of(BLOCK_OAK_SAPLING), 0);
    CHECK_EQ_INT(crop_planted_by(ITEM_SEEDS), BLOCK_WHEAT);
    CHECK_EQ_INT(crop_planted_by(ITEM_CARROT), BLOCK_CARROTS);
    CHECK_EQ_INT(crop_planted_by(ITEM_POTATO), BLOCK_POTATOES);
    CHECK_EQ_INT(crop_planted_by(ITEM_BAKED_POTATO) + crop_planted_by(ITEM_BONE_MEAL) + crop_planted_by(ITEM_WHEAT), 0);
}

static void crop_plant_grow(void)
{
    FarmClock f;
    int x, at[3], k, bad = 0, ripe = 0;

    test_world_cleared(&s_w);
    for (x = 0; x < 8; x++)
        world_set(&s_w, x, L, 0, BLOCK_FARMLAND);
    world_set(&s_w, 0, L + 2, 4, BLOCK_WATER); /* wet */
    CHECK_EQ_INT(farm_use(&s_w, ITEM_CARROT, 0, L, 0), FARM_PLANTED);
    CHECK_EQ_INT(world_get(&s_w, 0, L + 1, 0), BLOCK_CARROTS);
    CHECK_EQ_INT(farm_use(&s_w, ITEM_POTATO, 1, L, 0), FARM_PLANTED);
    CHECK_EQ_INT(world_get(&s_w, 1, L + 1, 0), BLOCK_POTATOES);
    CHECK_EQ_INT(farm_use(&s_w, ITEM_BAKED_POTATO, 2, L, 0), FARM_NONE); /* a baked one grows nothing */
    CHECK_EQ_INT(world_get(&s_w, 2, L + 1, 0), BLOCK_AIR);
    world_set(&s_w, 3, L, 0, BLOCK_GRASS);
    CHECK_EQ_INT(farm_use(&s_w, ITEM_CARROT, 3, L, 0), FARM_NONE); /* farmland only */
    for (x = 2; x < 8; x++)
        world_set(&s_w, x, L + 1, 0, x & 1 ? BLOCK_POTATOES : BLOCK_CARROTS);
    world_set(&s_w, 3, L, 0, BLOCK_FARMLAND);
    farm_clock_init(&f, 99u);
    f.rain = true;
    for (k = 0; k < (int)(30.0f * 20.0f * FARM_STAGE_SECONDS); k++)
        if (farm_grow(&f, &s_w, 0, 0, FRAME, at)) {
            int b = world_get(&s_w, at[0], at[1], at[2]);

            bad += crop_ripe_of(b) == BLOCK_AIR && b != BLOCK_DIRT;
        }
    CHECK_EQ_INT(bad, 0);
    for (x = 0; x < 8; x++) /* every one ripe, none past ripe */
        ripe += world_get(&s_w, x, L + 1, 0) == (x & 1 ? BLOCK_POTATOES_RIPE : BLOCK_CARROTS_RIPE);
    CHECK_EQ_INT(ripe, 8);
}

static int count_of(const Dropped *d, int id)
{
    int k, n = 0;

    for (k = 0; k < DROPPED_MAX; k++)
        n += d->d[k].live && d->d[k].id == id ? d->d[k].count : 0;
    return n;
}

static void crop_drops(void)
{
    Dropped d;
    int k, x, lo = 99, hi = 0, seen[CROP_ROOTS_MAX + 1] = { 0 };

    for (k = 0; k < 3; k++) {
        CHECK_EQ_INT(item_drop_of(BLOCK_CARROTS + k), ITEM_CARROT);
        CHECK_EQ_INT(item_drop_of(BLOCK_POTATOES + k), ITEM_POTATO);
        CHECK_EQ_INT(crop_drop_count(7u, 1, L, 1, BLOCK_CARROTS + k) == 1, k < 2);
    }
    CHECK_EQ_INT(item_drop_of(BLOCK_WHEAT), ITEM_SEEDS); /* wheat as before */
    CHECK_EQ_INT(item_drop_of(BLOCK_WHEAT_RIPE), ITEM_WHEAT);
    CHECK_EQ_INT(crop_drop_count(7u, 1, L, 1, BLOCK_WHEAT_RIPE), 1);
    for (x = 0; x < 600; x++) {
        int n = crop_drop_count(2026u, x, L, x * 7, x & 1 ? BLOCK_POTATOES_RIPE : BLOCK_CARROTS_RIPE);

        lo = n < lo ? n : lo;
        hi = n > hi ? n : hi;
        seen[n >= 0 && n <= CROP_ROOTS_MAX ? n : 0]++;
    }
    CHECK_EQ_INT(lo, CROP_ROOTS_MIN);
    CHECK_EQ_INT(hi, CROP_ROOTS_MAX);
    for (k = CROP_ROOTS_MIN; k <= CROP_ROOTS_MAX; k++)
        CHECK_EQ_INT(seen[k] > 600 / 3 * 7 / 10, 1);
    dropped_init(&d);
    use_broke(&d, &k_survival, 2026u, 5, L, 7, BLOCK_CARROTS_RIPE, BLOCK_AIR, BLOCK_AIR);
    CHECK_EQ_INT(count_of(&d, ITEM_CARROT), crop_drop_count(2026u, 5, L, 7, BLOCK_CARROTS_RIPE));
    CHECK_EQ_INT(count_of(&d, ITEM_SEEDS), 0); /* no seeds from a carrot */
    dropped_init(&d);
    use_broke(&d, &k_survival, 2026u, 5, L, 7, BLOCK_POTATOES + 1, BLOCK_AIR, BLOCK_AIR);
    CHECK_EQ_INT(count_of(&d, ITEM_POTATO), 1);
    dropped_init(&d); /* the farmland under ripe potatoes broken: dirt, and the potatoes' whole crop */
    use_broke(&d, &k_survival, 2026u, 5, L - 1, 7, BLOCK_FARMLAND, BLOCK_POTATOES_RIPE, BLOCK_AIR);
    CHECK_EQ_INT(count_of(&d, ITEM_POTATO), crop_drop_count(2026u, 5, L, 7, BLOCK_POTATOES_RIPE));
}

static void bone_meal(void)
{
    Hotbar hb;
    int k;

    test_world_cleared(&s_w);
    for (k = 0; k < 6; k++)
        world_set(&s_w, k, L, 0, BLOCK_FARMLAND);
    world_set(&s_w, 0, L + 1, 0, BLOCK_WHEAT);
    world_set(&s_w, 1, L + 1, 0, BLOCK_CARROTS + 1);
    world_set(&s_w, 2, L + 1, 0, BLOCK_POTATOES);
    world_set(&s_w, 3, L + 1, 0, BLOCK_WHEAT_RIPE);
    CHECK_EQ_INT(crop_bone_meal(&s_w, 0, L + 1, 0, 1u), 1);
    CHECK_EQ_INT(world_get(&s_w, 0, L + 1, 0), BLOCK_WHEAT_RIPE);
    CHECK_EQ_INT(crop_bone_meal(&s_w, 1, L + 1, 0, 1u), 1);
    CHECK_EQ_INT(world_get(&s_w, 1, L + 1, 0), BLOCK_CARROTS_RIPE);
    CHECK_EQ_INT(crop_bone_meal(&s_w, 2, L + 1, 0, 1u), 1);
    CHECK_EQ_INT(world_get(&s_w, 2, L + 1, 0), BLOCK_POTATOES_RIPE);
    CHECK_EQ_INT(crop_bone_meal(&s_w, 3, L + 1, 0, 1u), 0); /* ripe already: nothing, none used */
    CHECK_EQ_INT(crop_bone_meal(&s_w, 4, L, 0, 1u), 0);     /* bare farmland */
    CHECK_EQ_INT(world_get(&s_w, 4, L, 0), BLOCK_FARMLAND);
    for (k = 0; k < 9; k++) /* a sapling on grass: its tree at once */
        world_set(&s_w, 20 + k % 3, L, 20 + k / 3, BLOCK_GRASS);
    world_set(&s_w, 21, L + 1, 21, BLOCK_OAK_SAPLING);
    CHECK_EQ_INT(crop_bone_meal(&s_w, 21, L + 1, 21, 7u), 1);
    CHECK_EQ_INT(world_get(&s_w, 21, L + 1, 21), BLOCK_LOG);
    /* In the hand: survival uses one, creative none; nothing grown, nothing used. */
    hotbar_init(&hb);
    hb.block[0] = ITEM_BONE_MEAL;
    hb.count[0] = 2;
    world_set(&s_w, 0, L + 1, 0, BLOCK_WHEAT);
    CHECK_EQ_INT(crop_use_bone_meal(&s_w, &hb, &k_survival, 0, L + 1, 0), 1);
    CHECK_EQ_INT(hb.count[0], 1);
    CHECK_EQ_INT(crop_use_bone_meal(&s_w, &hb, &k_survival, 0, L + 1, 0), 0);
    CHECK_EQ_INT(hb.count[0], 1);
    world_set(&s_w, 0, L + 1, 0, BLOCK_WHEAT);
    CHECK_EQ_INT(crop_use_bone_meal(&s_w, &hb, &k_creative, 0, L + 1, 0), 1);
    CHECK_EQ_INT(hb.count[0], 1);
    hb.block[0] = ITEM_BONE;
    world_set(&s_w, 0, L + 1, 0, BLOCK_WHEAT);
    CHECK_EQ_INT(crop_use_bone_meal(&s_w, &hb, &k_survival, 0, L + 1, 0), 0); /* a bone is not bone meal */
    CHECK_EQ_INT(world_get(&s_w, 0, L + 1, 0), BLOCK_WHEAT);
}

static void crop_items(void)
{
    int grid[CRAFT_CELLS], k;
    const Recipe *r;

    CHECK_EQ_INT(item_tile(ITEM_CARROT), TILE_CARROT);
    CHECK_EQ_INT(item_tile(ITEM_POTATO), TILE_POTATO);
    CHECK_EQ_INT(item_tile(ITEM_BAKED_POTATO), TILE_BAKED_POTATO);
    CHECK_EQ_INT(item_tile(ITEM_BONE_MEAL), TILE_BONE_MEAL);
    CHECK_EQ_INT(item_food(ITEM_CARROT), ITEM_CARROT_FOOD);
    CHECK_EQ_INT(item_food(ITEM_POTATO), ITEM_POTATO_FOOD);
    CHECK_EQ_INT(item_food(ITEM_BAKED_POTATO), ITEM_BAKED_POTATO_FOOD);
    CHECK_EQ_INT(item_food(ITEM_BONE_MEAL), 0);
    CHECK_EQ_INT(item_food(ITEM_BAKED_POTATO) > item_food(ITEM_POTATO), 1);
    CHECK_EQ_INT(furnace_result(ITEM_POTATO), ITEM_BAKED_POTATO);
    CHECK_EQ_INT(furnace_result(ITEM_CARROT), BLOCK_AIR);
    CHECK_EQ_INT(furnace_result(ITEM_RAW_SALMON), ITEM_COOKED_SALMON); /* the chain behind still answers */
    for (k = 0; k < CRAFT_CELLS; k++)
        grid[k] = BLOCK_AIR;
    grid[4] = ITEM_BONE;
    r = recipe_match(grid);
    CHECK_EQ_INT(r != NULL && r->out == ITEM_BONE_MEAL && r->n == BONE_MEAL_PER_BONE, 1);
}

static void crop_art(void)
{
    int t, x, y, clear, solid, orange = 0, differ = 0;

    for (t = TILE_CROP_FIRST; t < TILE_CROP_END; t++) {
        clear = solid = 0;
        for (y = 0; y < BLOCKTEX_TILE; y++)
            for (x = 0; x < BLOCKTEX_TILE; x++) {
                uint32_t c = blocktex_crop_texel(t, x, y);

                clear += (c & 0xFFu) == 0;
                solid += (c & 0xFFu) == 0xFFu;
                if (t == TILE_CARROTS_0 + 2 || t == TILE_CARROT)
                    orange += (c >> 24) > 200 && ((c >> 16) & 0xFFu) > 90 && ((c >> 16) & 0xFFu) < 170 &&
                              ((c >> 8) & 0xFFu) < 80;
                if (t > TILE_CARROTS_0 && t < TILE_CARROTS_0 + 3)
                    differ += c != blocktex_crop_texel(t - 1, x, y);
            }
        CHECK_EQ_INT(clear > 40 && solid > 12 && clear + solid == BLOCKTEX_TILE * BLOCKTEX_TILE, 1); /* cut out */
    }
    CHECK_EQ_INT(orange > 10, 1);
    CHECK_EQ_INT(differ > 20, 1); /* each stage its own picture */
    CHECK_EQ_INT(blocktex_crop_texel(TILE_CROP_FIRST - 1, 7, 7) | blocktex_crop_texel(TILE_CROP_END, 7, 7), 0u);
    CHECK_EQ_INT(blocktex_crop_rows_ok(), 1);
}

static void crop_trades(void)
{
    int n, k, carrots = 0, potatoes = 0;
    const TradeOffer *o = trade_offers(VILL_GROWER, &n);

    CHECK_EQ_INT(n, TRADE_MAX);
    for (k = 0; k < n; k++) {
        carrots += o[k].cost == ITEM_EMERALD && o[k].goods == ITEM_CARROT && o[k].goods_n > 0;
        potatoes += o[k].cost == ITEM_EMERALD && o[k].goods == ITEM_POTATO && o[k].goods_n > 0;
    }
    CHECK_EQ_INT(carrots == 1 && potatoes == 1, 1);
    CHECK_EQ_INT(o[0].cost == ITEM_WHEAT && o[3].goods == ITEM_SEEDS, 1); /* the old four keep their places */
    for (k = 1; k < VILL_JOBS; k++) { /* the others keep their four */
        o = trade_offers(k, &n);
        CHECK_EQ_INT(n, 4);
    }
    for (k = 0; k < TRADE_MAX; k++) { /* every button on the panel, over the hotbar */
        int x = TRADE_UI_X0 + (k % TRADE_UI_COLS) * (TRADE_UI_WIDTH + TRADE_UI_GAP);
        int y = TRADE_UI_Y0 + (k / TRADE_UI_COLS) * (TRADE_UI_HEIGHT + TRADE_UI_GAP);

        CHECK_EQ_INT(x >= BAG_X0 && x + TRADE_UI_WIDTH <= 320 - BAG_X0, 1);
        CHECK_EQ_INT(y + TRADE_UI_HEIGHT <= HOTBAR_Y0 - BAG_PAD, 1);
        CHECK_EQ_INT(trade_ui_offer_at(x + TRADE_UI_WIDTH - 2, y + TRADE_UI_HEIGHT - 2), k);
        CHECK_EQ_INT(TRADE_UI_GOODS_DX + HOTBAR_PITCH <= TRADE_UI_WIDTH, 1); /* the goods' slot inside its button */
    }
}

void test_crops(void)
{
    crop_ids();
    crop_plant_grow();
    crop_drops();
    bone_meal();
    crop_items();
    crop_art();
    crop_trades();
}
