#include <stdint.h>
#include <string.h>

#include "bag.h"
#include "block.h"
#include "dropped.h"
#include "dye.h"
#include "enchant.h"
#include "gamemode.h"
#include "hotbar.h"
#include "item.h"
#include "place.h"
#include "player.h"
#include "save.h"
#include "silk.h"
#include "survival.h"
#include "test.h"
#include "tool.h"
#include "use.h"
#include "weather.h"
#include "world.h"
#include "xp.h"

/* dye- group: the new blocks in use. Lapis ore drops 4 to 9 lapis lazuli
 * to a stone pickaxe or better (itself with Silk Touch), and 3 experience;
 * a cocoa pod drops 3 beans, broken or fallen with its jungle log; beans
 * plant a pod on a jungle log's side only; lily of the valley drops itself.
 * A chunk and a world.dat keep the new ids. Recipes and looks: test_dye.c. */

#define L 64 /* the height the scenes stand at */

static World s_w;
static Chunk s_a, s_b;
static uint8_t s_buf[SAVE_CHUNK_FILE_MAX];
static const GameRules k_survival = { GAMEMODE_SURVIVAL, DEATH_NORMAL };
static const GameRules k_creative = { GAMEMODE_CREATIVE, DEATH_NORMAL };
static const int k_sides[4] = { FACE_POS_X, FACE_NEG_X, FACE_POS_Z, FACE_NEG_Z };

/* Breaking block at (x, L, 0) with tool: how many of id dropped, and in
 * *other how many of anything else. */
static int drops(int block, int tool, int x, int id, int *other)
{
    Dropped d;
    int k, n = 0;

    dropped_init(&d);
    *other = 0;
    use_broke(&d, &k_survival, 2026u, x, L, 0, block, BLOCK_AIR, tool);
    for (k = 0; k < DROPPED_MAX; k++)
        if (d.d[k].live) {
            if (d.d[k].id == id)
                n += d.d[k].count;
            else
                *other += d.d[k].count;
        }
    return n;
}

static void lapis_drops(void)
{
    int x, n, other, ok = 1, lo = 99, hi = 0, xp;
    Survival s;

    for (x = 0; x < 200; x++) {
        n = drops(BLOCK_LAPIS_ORE, ITEM_STONE_PICKAXE, x, ITEM_LAPIS_LAZULI, &other);
        ok &= n == dye_drop_count(2026u, x, L, 0, BLOCK_LAPIS_ORE) && other == 0;
        ok &= n >= DYE_LAPIS_MIN && n <= DYE_LAPIS_MAX;
        lo = n < lo ? n : lo;
        hi = n > hi ? n : hi;
    }
    CHECK_EQ_INT(ok, 1);
    CHECK_EQ_INT(lo, DYE_LAPIS_MIN); /* every count turns up */
    CHECK_EQ_INT(hi, DYE_LAPIS_MAX);
    CHECK_EQ_INT(drops(BLOCK_LAPIS_ORE, ITEM_IRON_PICKAXE, 7, ITEM_LAPIS_LAZULI, &other),
                 dye_drop_count(2026u, 7, L, 0, BLOCK_LAPIS_ORE));
    /* Nothing to a wooden pickaxe or a hand. */
    CHECK_EQ_INT(drops(BLOCK_LAPIS_ORE, ITEM_WOOD_PICKAXE, 3, ITEM_LAPIS_LAZULI, &other) + other, 0);
    CHECK_EQ_INT(drops(BLOCK_LAPIS_ORE, BLOCK_AIR, 3, ITEM_LAPIS_LAZULI, &other) + other, 0);
    /* Silk Touch: the ore itself, one. */
    CHECK_EQ_INT(drops(BLOCK_LAPIS_ORE, ench_apply(ITEM_STONE_PICKAXE, ENCH_SILK_TOUCH, 1), 3, BLOCK_LAPIS_ORE,
                       &other),
                 1);
    CHECK_EQ_INT(other, 0);
    /* 3 experience to a pickaxe that takes it; none with Silk Touch. */
    memset(&s, 0, sizeof s);
    xp = use_broke_xp(&s, &k_survival, BLOCK_LAPIS_ORE, ITEM_STONE_PICKAXE);
    CHECK_EQ_INT(xp, XP_ORE_LAPIS);
    CHECK_EQ_INT(XP_ORE_LAPIS, 3);
    CHECK_EQ_INT(use_broke_xp(&s, &k_survival, BLOCK_LAPIS_ORE, ITEM_WOOD_PICKAXE), 0);
    CHECK_EQ_INT(use_broke_xp(&s, &k_survival, BLOCK_LAPIS_ORE, ench_apply(ITEM_STONE_PICKAXE, ENCH_SILK_TOUCH, 1)),
                 0);
    /* The count is the same every time at one place. */
    CHECK_EQ_INT(dye_drop_count(5u, 1, 2, 3, BLOCK_LAPIS_ORE), dye_drop_count(5u, 1, 2, 3, BLOCK_LAPIS_ORE));
    CHECK_EQ_INT(dye_drop_count(5u, 1, 2, 3, BLOCK_STONE), 1);
}

static void other_drops(void)
{
    int k, other, ok = 1;

    for (k = 0; k < 4; k++) /* a pod, by hand or by axe: three beans */
        ok &= drops(BLOCK_COCOA + k, BLOCK_AIR, k, ITEM_COCOA_BEANS, &other) == DYE_COCOA_BEANS && other == 0 &&
              drops(BLOCK_COCOA + k, ITEM_STONE_AXE, k, ITEM_COCOA_BEANS, &other) == DYE_COCOA_BEANS && other == 0;
    CHECK_EQ_INT(ok, 1);
    CHECK_EQ_INT(drops(BLOCK_LILY_OF_THE_VALLEY, BLOCK_AIR, 0, BLOCK_LILY_OF_THE_VALLEY, &other), 1);
    CHECK_EQ_INT(other, 0);
    CHECK_EQ_INT(item_drop_of(BLOCK_COCOA_WEST), ITEM_COCOA_BEANS);
    CHECK_EQ_INT(item_drop_of(BLOCK_LAPIS_ORE), ITEM_LAPIS_LAZULI);
}

/* Pods hung on a jungle log: world_hung()'s bits, the log breaking takes
 * them, each fallen one drops three beans in a survival world. */
static void pods_fall(void)
{
    Dropped d;
    int i, all = 0, n = 0, k;

    test_world_cleared(&s_w);
    world_set(&s_w, 0, L, 0, BLOCK_JUNGLE_LOG);
    for (i = 0; i < 4; i++) {
        int f = k_sides[i];

        world_set(&s_w, block_face_dx(f), L, block_face_dz(f), block_cocoa_facing(f));
        all |= 1 << (f + WORLD_HUNG_COCOA) | 1 << (f + WORLD_HUNG_RIPE); /* cocoa-: these are ripe ones */
    }
    world_set(&s_w, 0, L + 1, 1, block_cocoa_facing(FACE_POS_Z)); /* on the cell above */
    world_set(&s_w, 0, L - 1, -1, block_cocoa_facing(FACE_POS_Z)); /* faces the log's way: on another cell */
    CHECK_EQ_INT(world_hung(&s_w, 0, L, 0), all);
    CHECK_EQ_INT(world_hung(&s_w, 0, L + 1, 0), 1 << (FACE_POS_Z + WORLD_HUNG_COCOA) | 1 << (FACE_POS_Z + WORLD_HUNG_RIPE));
    CHECK_EQ_INT(world_hung(&s_w, 0, L - 1, 0), 0);
    CHECK_EQ_INT(world_break(&s_w, 0, L, 0), 1);
    for (i = 0; i < 4; i++)
        n += world_get(&s_w, block_face_dx(k_sides[i]), L, block_face_dz(k_sides[i])) != BLOCK_AIR;
    CHECK_EQ_INT(n, 0);
    dropped_init(&d);
    CHECK_EQ_INT(use_hung(&d, &k_survival, 0, L, 0, all), 4);
    for (n = 0, k = 0; k < DROPPED_MAX; k++)
        if (d.d[k].live)
            n += d.d[k].id == ITEM_COCOA_BEANS ? d.d[k].count : 1000;
    CHECK_EQ_INT(n, 4 * DYE_COCOA_BEANS);
    CHECK_EQ_INT(use_hung(&d, &k_creative, 0, L, 0, all), 0);
    /* A pod's own break leaves its log. */
    world_set(&s_w, 4, L, 4, BLOCK_JUNGLE_LOG);
    world_set(&s_w, 5, L, 4, block_cocoa_facing(FACE_POS_X));
    CHECK_EQ_INT(world_break(&s_w, 5, L, 4), 1);
    CHECK_EQ_INT(world_get(&s_w, 4, L, 4), BLOCK_JUNGLE_LOG);
}

static int put(const Player *p, int x, int y, int z, int face, int b)
{
    RayHit h = { x, y, z, face, 1.0f };
    int px, py, pz;

    return place_block(&s_w, p, &h, b, &px, &py, &pz);
}

/* Beans: a pod on a jungle log's side, facing out of it; never on a top or
 * a bottom, nor on an oak log or stone. A lily stands on grass. */
static void planting(void)
{
    Player far = { 30.5f, (float)L, 30.5f, 0.0f, true };
    int i;

    test_world_cleared(&s_w);
    world_set(&s_w, 0, L, 0, BLOCK_JUNGLE_LOG);
    for (i = 0; i < 4; i++) {
        int f = k_sides[i];

        CHECK_EQ_INT(put(&far, 0, L, 0, f, ITEM_COCOA_BEANS), 1);
        CHECK_EQ_INT(world_get(&s_w, block_face_dx(f), L, block_face_dz(f)), block_cocoa_facing_stage(f, COCOA_SMALL)); /* cocoa-: beans plant a small pod */
    }
    CHECK_EQ_INT(put(&far, 0, L, 0, FACE_POS_Y, ITEM_COCOA_BEANS), 0);
    CHECK_EQ_INT(put(&far, 0, L, 0, FACE_NEG_Y, ITEM_COCOA_BEANS), 0);
    CHECK_EQ_INT(world_get(&s_w, 0, L + 1, 0) + world_get(&s_w, 0, L - 1, 0), BLOCK_AIR);
    world_set(&s_w, 6, L, 0, BLOCK_LOG);
    world_set(&s_w, 9, L, 0, BLOCK_STONE);
    CHECK_EQ_INT(put(&far, 6, L, 0, FACE_POS_Z, ITEM_COCOA_BEANS), 0);
    CHECK_EQ_INT(put(&far, 9, L, 0, FACE_POS_Z, ITEM_COCOA_BEANS), 0);
    CHECK_EQ_INT(put(&far, 9, L, 0, FACE_POS_Z, BLOCK_COCOA), 0); /* the block id, the same */
    CHECK_EQ_INT(world_get(&s_w, 6, L, 1) + world_get(&s_w, 9, L, 1), BLOCK_AIR);
    /* The instrument: the jungle log beside them takes one. */
    world_set(&s_w, 9, L, 4, BLOCK_JUNGLE_LOG);
    CHECK_EQ_INT(put(&far, 9, L, 4, FACE_NEG_X, BLOCK_COCOA_NORTH), 1);
    CHECK_EQ_INT(world_get(&s_w, 8, L, 4), block_cocoa_facing(FACE_NEG_X));
    /* A lily on grass, as the other flowers. */
    world_set(&s_w, 12, L, 12, BLOCK_GRASS);
    CHECK_EQ_INT(put(&far, 12, L, 12, FACE_POS_Y, BLOCK_LILY_OF_THE_VALLEY), 1);
    CHECK_EQ_INT(world_get(&s_w, 12, L + 1, 12), BLOCK_LILY_OF_THE_VALLEY);
}

/* A chunk with every new block, and a world.dat with the new items in the
 * hotbar and bag, read back the same. */
static void saving(void)
{
    SaveInfo info, out;
    uint8_t buf[SAVE_INFO_SIZE];
    long n;
    int b, i;

    memset(&s_a, 0, sizeof s_a);
    for (b = BLOCK_LAPIS_ORE; b < BLOCK_COUNT; b++)
        s_a.blocks[L][(b - BLOCK_LAPIS_ORE) % CHUNK_SIZE][3 + (b - BLOCK_LAPIS_ORE) / CHUNK_SIZE] = (uint8_t)b; /* und-: more than 16 */
    n = (long)save_chunk_pack(&s_a, 1, -1, s_buf);
    memset(s_b.blocks, 0x55, sizeof s_b.blocks);
    CHECK_EQ_INT(save_chunk_unpack(s_buf, n, 1, -1, &s_b), 1);
    CHECK_EQ_INT(memcmp(s_a.blocks, s_b.blocks, sizeof s_a.blocks), 0);
    memset(&info, 0, sizeof info);
    info.seed = 2026u;
    info.y = 70.0f;
    info.daytime = 0.25f;
    weather_init(&info.weather, info.seed);
    info.rules = k_survival;
    info.health = SURVIVAL_MAX;
    info.food = SURVIVAL_MAX;
    for (i = 0; i < 3; i++) {
        info.hotbar[i] = (uint16_t)(ITEM_INK_SAC + i);
        info.hotbar_count[i] = (uint8_t)(10 + i);
    }
    info.hotbar[3] = BLOCK_LAPIS_ORE;
    info.hotbar_count[3] = 1;
    for (i = 0; i < DYE_COUNT && i < BAG_SLOTS; i++) {
        info.bag[i] = (uint16_t)(ITEM_DYE_WHITE + i);
        info.bag_count[i] = 64;
    }
    save_info_pack(&info, buf);
    memset(&out, 0, sizeof out);
    CHECK_EQ_INT(save_info_unpack(buf, SAVE_INFO_SIZE, &out), 1);
    CHECK_EQ_INT(memcmp(out.hotbar, info.hotbar, sizeof info.hotbar), 0);
    CHECK_EQ_INT(memcmp(out.hotbar_count, info.hotbar_count, sizeof info.hotbar_count), 0);
    CHECK_EQ_INT(memcmp(out.bag, info.bag, sizeof info.bag), 0);
    CHECK_EQ_INT(out.bag[DYE_COUNT - 1], ITEM_DYE_END - 1); /* black dye */
}

void test_dye_use(void)
{
    lapis_drops();
    other_drops();
    pods_fall();
    planting();
    saving();
}
