#include <string.h>

#include "block.h"
#include "blocktex.h"
#include "creature.h"
#include "item.h"
#include "mapcolor.h"
#include "mesh.h"
#include "mine.h"
#include "picker.h"
#include "recipe.h"
#include "sfx.h"
#include "test.h"
#include "tool.h"
#include "use.h"

/* itm- group (steve, 12-01): Minecraft's own ingredients for the recipes
 * that had stand-ins. A sheep drops white wool and a cow leather besides
 * their meat; sugar cane and the cobweb are blocks at the end of block.h;
 * leather, paper, the book and the iron nugget items at the end of item.h,
 * their tiles in the free row 13; paper from three cane, a book from three
 * paper and a leather (shapeless), the bookshelf and enchanting table from
 * books, nuggets from and to an ingot, the lantern from nuggets, the barrel
 * from slabs. The cobweb is not solid, drawn as crossed quads, slow to
 * break and drops nothing (swd-: but string to a sword, test_swd.c). */

static Creatures s_cs;
static Dropped s_d;
static uint32_t s_atlas[BLOCKTEX_TEXELS];
static MeshVertex s_v[256];

static void check_ids(void)
{
    CHECK_EQ_INT(BLOCK_SUGAR_CANE, BLOCK_LAVA_FALL + 1); /* at the end: no saved id moves */
    CHECK_EQ_INT(BLOCK_COBWEB, BLOCK_SUGAR_CANE + 1);
    CHECK_EQ_INT(BLOCK_LAPIS_ORE, BLOCK_COBWEB + 1); /* dye-: its blocks after, test_dye.c */
    CHECK_EQ_INT(ITEM_LEATHER, ITEM_SILK_END); /* after Silk Touch's tools: no saved id moves */
    CHECK_EQ_INT(ITEM_WOOD_SWORD, ITEM_IRON_NUGGET + 1); /* swd-: the swords after it, test_swd.c */
    /* The tiles: row 13's free columns, clear of the sun's block (206, 207, 222, 223). */
    CHECK_EQ_INT(TILE_ITM_FIRST, 13 * BLOCKTEX_PER_ROW);
    CHECK_EQ_INT(TILE_ITM_END <= 13 * BLOCKTEX_PER_ROW + 14, 1);
    CHECK_EQ_INT(TILE_ITM_FIRST >= TILE_COUNT, 1);
}

static void check_blocks(void)
{
    int f;

    CHECK_EQ_INT(block_is_plant(BLOCK_SUGAR_CANE), 1);
    CHECK_EQ_INT(block_is_crop(BLOCK_SUGAR_CANE), 0);
    CHECK_EQ_INT(block_solid(BLOCK_SUGAR_CANE), 0);
    CHECK_EQ_INT(block_solid(BLOCK_COBWEB), 0); /* walked through, as fast as air */
    CHECK_EQ_INT(block_opaque(BLOCK_COBWEB), 0);
    CHECK_EQ_INT(block_is_plant(BLOCK_COBWEB), 0); /* hangs anywhere: needs no ground */
    for (f = 0; f < FACE_COUNT; f++) {
        CHECK_EQ_INT(block_face_tile(BLOCK_SUGAR_CANE, f), TILE_SUGAR_CANE);
        CHECK_EQ_INT(block_face_tile(BLOCK_COBWEB, f), TILE_COBWEB);
    }
    CHECK_EQ_INT(mesh_block(s_v, 0, 0, 0, BLOCK_COBWEB), MESH_PLANT_VERTS); /* crossed quads */
    CHECK_EQ_INT(mesh_block(s_v, 0, 0, 0, BLOCK_SUGAR_CANE), MESH_PLANT_VERTS);
    /* Breaking: cane at once, a cobweb slowly by hand or any tool but a sword (swd-). */
    CHECK_NEAR(mine_time(BLOCK_SUGAR_CANE), 0.0f, 0.0001f);
    CHECK_NEAR(mine_time(BLOCK_COBWEB), 20.0f, 0.0001f);
    CHECK_NEAR(mine_time_with(BLOCK_COBWEB, ITEM_IRON_PICKAXE), 20.0f, 0.0001f);
    CHECK_NEAR(mine_time_with(BLOCK_COBWEB, ITEM_STONE_AXE), 20.0f, 0.0001f);
    CHECK_EQ_INT(sfx_material(BLOCK_SUGAR_CANE), SFX_SOFT);
    CHECK_EQ_INT(sfx_material(BLOCK_COBWEB), SFX_SOFT);
}

/* Is the map colour of block not the grey of a block the map has none for? */
static int map_coloured(int block)
{
    int rgb[3], none[3];

    map_block_rgb(block, rgb);
    map_block_rgb(TEST_NO_BLOCK, none);
    return rgb[0] != none[0] || rgb[1] != none[1] || rgb[2] != none[2];
}

static void check_tiles_and_lists(void)
{
    static const int items[4] = { ITEM_LEATHER, ITEM_PAPER, ITEM_BOOK, ITEM_IRON_NUGGET };
    static const int tiles[4] = { TILE_LEATHER, TILE_PAPER, TILE_BOOK, TILE_IRON_NUGGET };
    int i, t, x, y, cane = 0, web = 0;

    for (i = 0; i < 4; i++)
        CHECK_EQ_INT(item_tile(items[i]), tiles[i]);
    blocktex_build(s_atlas);
    for (t = TILE_ITM_FIRST; t < TILE_ITM_END; t++) {
        int tx = (t % BLOCKTEX_PER_ROW) * BLOCKTEX_TILE, ty = (t / BLOCKTEX_PER_ROW) * BLOCKTEX_TILE;
        int clear = 0, solid = 0, odd = 0, magenta = 0;

        for (y = 0; y < BLOCKTEX_TILE; y++)
            for (x = 0; x < BLOCKTEX_TILE; x++) {
                uint32_t p = s_atlas[(ty + y) * BLOCKTEX_SIZE + tx + x];

                clear += (p & 0xFF) == 0;
                solid += (p & 0xFF) == 0xFF;
                odd += (p & 0xFF) != 0 && (p & 0xFF) != 0xFF;
                magenta += p == 0xFF00FFFFu;
            }
        CHECK_EQ_INT(odd, 0);     /* cut out, as the plants and the items */
        CHECK_EQ_INT(magenta, 0); /* drawn, not the missing tile's check */
        CHECK_EQ_INT(clear > 0 && solid > 16, 1);
    }
    for (i = 0; i < picker_count(); i++) {
        cane += picker_block(i) == BLOCK_SUGAR_CANE;
        web += picker_block(i) == BLOCK_COBWEB;
    }
    CHECK_EQ_INT(cane, 1);
    CHECK_EQ_INT(web, 1);
    CHECK_EQ_INT(map_coloured(BLOCK_SUGAR_CANE), 1);
    CHECK_EQ_INT(map_coloured(BLOCK_COBWEB), 1);
}

/* Drops of id in s_d. */
static int dropped_of(int id)
{
    int k, n = 0;

    for (k = 0; k < DROPPED_MAX; k++)
        if (s_d.d[k].live && s_d.d[k].id == id)
            n += s_d.d[k].count;
    return n;
}

static void check_web_drops(void)
{
    static const int tools[5] = { BLOCK_AIR, ITEM_WOOD_PICKAXE, ITEM_STONE_AXE, ITEM_IRON_PICKAXE,
                                  ITEM_WOOD_SHOVEL };
    GameRules r;
    int i;

    gamerules_new(&r); /* survival */
    CHECK_EQ_INT(item_drop_of(BLOCK_COBWEB), BLOCK_AIR);
    CHECK_EQ_INT(item_drop_of(BLOCK_SUGAR_CANE), BLOCK_SUGAR_CANE);
    for (i = 0; i < 5; i++) {
        dropped_init(&s_d);
        CHECK_EQ_INT(use_broke(&s_d, &r, 2026u, 0, 70, 0, BLOCK_COBWEB, BLOCK_AIR, tools[i]), 0);
        CHECK_EQ_INT(dropped_live(&s_d), 0);
    }
    dropped_init(&s_d);
    CHECK_EQ_INT(use_broke(&s_d, &r, 2026u, 0, 70, 0, BLOCK_SUGAR_CANE, BLOCK_AIR, BLOCK_AIR) > 0, 1);
    CHECK_EQ_INT(dropped_of(BLOCK_SUGAR_CANE), 1);
}

/* A kind of animal standing at slot i, killed by enough hand hits in rules r. */
static void kill(int i, int kind, uint32_t rng, const GameRules *r)
{
    Creature *c = &s_cs.c[i];
    Hotbar hb;
    int k;

    memset(&hb, 0, sizeof hb);
    c->live = true;
    c->kind = kind;
    c->x = 0.0f;
    c->y = 70.0f;
    c->z = 0.0f;
    c->t = -1.0f;
    c->harm = 0;
    c->rng = rng;
    for (k = 0; k < 40 && c->live; k++) {
        c->hurt = 0.0f;
        use_hit(&s_d, &s_cs, &hb, r, i, 0.0f, -1.0f);
    }
}

static void check_animal_drops(void)
{
    GameRules r;
    int k, seen[CREATURE_LEATHER_MAX + 2] = { 0 };

    CHECK_EQ_INT(creature_extra(CREATURE_SHEEP), BLOCK_WOOL_WHITE);
    CHECK_EQ_INT(creature_extra(CREATURE_COW), ITEM_LEATHER);
    CHECK_EQ_INT(creature_extra(CREATURE_PIG), BLOCK_AIR);
    CHECK_EQ_INT(creature_extra(CREATURE_CHICKEN), ITEM_FEATHER); /* ITM-22 reversed row 6-01h's "no feathers" */
    CHECK_EQ_INT(creature_extra_count(CREATURE_PIG, 77u), 0);
    for (k = 0; k < 400; k++) {
        int n = creature_extra_count(CREATURE_COW, (uint32_t)k * 7919u + 3u);

        CHECK_EQ_INT(creature_extra_count(CREATURE_SHEEP, (uint32_t)k * 7919u), 1);
        seen[n >= 0 && n <= CREATURE_LEATHER_MAX ? n : CREATURE_LEATHER_MAX + 1]++;
    }
    CHECK_EQ_INT(seen[CREATURE_LEATHER_MAX + 1], 0); /* never more than 2 */
    CHECK_EQ_INT(seen[0] > 50 && seen[1] > 50 && seen[2] > 50, 1); /* 0, 1 and 2 all come */
    /* A kill in survival: the meat and the wool, or the meat and the leather. */
    gamerules_new(&r);
    creatures_init(&s_cs);
    dropped_init(&s_d);
    kill(2, CREATURE_SHEEP, 99u, &r);
    CHECK_EQ_INT(s_cs.c[2].live, 0);
    CHECK_EQ_INT(dropped_of(ITEM_RAW_MUTTON), creature_meat_count(99u));
    CHECK_EQ_INT(dropped_of(BLOCK_WOOL_WHITE), 1);
    for (k = 0; k < 6; k++) {
        dropped_init(&s_d);
        kill(3, CREATURE_COW, 1000u + (uint32_t)k, &r);
        CHECK_EQ_INT(dropped_of(ITEM_RAW_BEEF), creature_meat_count(1000u + (uint32_t)k));
        CHECK_EQ_INT(dropped_of(ITEM_LEATHER), creature_extra_count(CREATURE_COW, 1000u + (uint32_t)k));
    }
    /* Creative: nothing. */
    r.mode = GAMEMODE_CREATIVE;
    dropped_init(&s_d);
    kill(4, CREATURE_SHEEP, 5u, &r);
    CHECK_EQ_INT(dropped_live(&s_d), 0);
}

/* What the 3 x 3 grid g makes (BLOCK_AIR for nothing), and how many in *n. */
static int makes(const int g[CRAFT_CELLS], int *n)
{
    const Recipe *r = recipe_match(g);

    *n = r != NULL ? r->n : 0;
    return r != NULL ? r->out : BLOCK_AIR;
}

/* A grid of fill with cell `mid` (or -1 for none) holding `in`. */
static void grid(int g[CRAFT_CELLS], int fill, int mid, int in)
{
    int i;

    for (i = 0; i < CRAFT_CELLS; i++)
        g[i] = i == mid ? in : fill;
}

static void check_recipes(void)
{
    static const int book_at[4][4] = { { 0, 1, 3, 4 }, { 4, 0, 1, 3 }, { 0, 4, 8, 2 }, { 6, 7, 8, 5 } };
    int g[CRAFT_CELLS], n, i, k;

    /* Paper: three cane in a row, any row. */
    for (k = 0; k < 3; k++) {
        grid(g, BLOCK_AIR, -1, 0);
        g[k * 3] = g[k * 3 + 1] = g[k * 3 + 2] = BLOCK_SUGAR_CANE;
        CHECK_EQ_INT(makes(g, &n), ITEM_PAPER);
        CHECK_EQ_INT(n, 3);
    }
    /* The book: three paper and a leather, anywhere (the leather in any of the four). */
    for (k = 0; k < 4; k++)
        for (i = 0; i < 4; i++) {
            int j;

            grid(g, BLOCK_AIR, -1, 0);
            for (j = 0; j < 4; j++)
                g[book_at[k][j]] = j == i ? ITEM_LEATHER : ITEM_PAPER;
            CHECK_EQ_INT(makes(g, &n), ITEM_BOOK);
            CHECK_EQ_INT(n, 1);
        }
    grid(g, BLOCK_AIR, -1, 0);
    g[0] = g[1] = g[3] = ITEM_PAPER;
    CHECK_EQ_INT(makes(g, &n), BLOCK_AIR); /* no leather */
    g[4] = ITEM_LEATHER;
    g[8] = ITEM_PAPER;
    CHECK_EQ_INT(makes(g, &n), BLOCK_AIR); /* one too many */
    g[8] = BLOCK_AIR;
    g[4] = ITEM_PAPER;
    CHECK_EQ_INT(makes(g, &n), BLOCK_AIR); /* four paper */
    CHECK_EQ_INT(recipe_shapeless(recipe_match((int[CRAFT_CELLS]){ ITEM_PAPER, ITEM_PAPER, 0, ITEM_PAPER,
                                                                   ITEM_LEATHER, 0, 0, 0, 0 })), 1);
    /* The bookshelf: planks, books, planks; sticks no more. */
    for (i = 0; i < 9; i++)
        g[i] = i / 3 == 1 ? ITEM_BOOK : BLOCK_SPRUCE_PLANKS;
    CHECK_EQ_INT(makes(g, &n), BLOCK_BOOKSHELF);
    g[3] = g[4] = g[5] = ITEM_STICK;
    CHECK_EQ_INT(makes(g, &n), BLOCK_AIR);
    /* The enchanting table: a book on top, not planks. */
    {
        int t[CRAFT_CELLS] = { BLOCK_AIR, ITEM_BOOK, BLOCK_AIR, ITEM_DIAMOND, BLOCK_OBSIDIAN, ITEM_DIAMOND,
                               BLOCK_OBSIDIAN, BLOCK_OBSIDIAN, BLOCK_OBSIDIAN };

        CHECK_EQ_INT(makes(t, &n), BLOCK_ENCHANT_TABLE);
        t[1] = BLOCK_PLANKS;
        CHECK_EQ_INT(makes(t, &n), BLOCK_AIR);
    }
    /* Nuggets: an ingot into nine, nine into an ingot. */
    grid(g, BLOCK_AIR, 4, ITEM_IRON_INGOT);
    CHECK_EQ_INT(makes(g, &n), ITEM_IRON_NUGGET);
    CHECK_EQ_INT(n, 9);
    grid(g, ITEM_IRON_NUGGET, -1, 0);
    CHECK_EQ_INT(makes(g, &n), ITEM_IRON_INGOT);
    CHECK_EQ_INT(n, 1);
    /* The lantern: eight nuggets round a torch; glass no more. */
    grid(g, ITEM_IRON_NUGGET, 4, BLOCK_TORCH);
    CHECK_EQ_INT(makes(g, &n), BLOCK_LANTERN);
    grid(g, BLOCK_GLASS, 4, BLOCK_TORCH);
    CHECK_EQ_INT(makes(g, &n), BLOCK_AIR);
    /* The barrel: planks with a wooden slab top and bottom; sticks no more. */
    {
        int b[CRAFT_CELLS] = { BLOCK_PLANKS, BLOCK_OAK_SLAB, BLOCK_PLANKS, BLOCK_PLANKS, BLOCK_AIR,
                               BLOCK_PLANKS, BLOCK_PLANKS, BLOCK_OAK_SLAB, BLOCK_PLANKS };

        CHECK_EQ_INT(makes(b, &n), BLOCK_BARREL);
        b[1] = b[7] = ITEM_STICK;
        CHECK_EQ_INT(makes(b, &n), BLOCK_AIR);
    }
    /* swd-: gone, now a sword gets string from a cobweb: two wheat make nothing. */
    grid(g, BLOCK_AIR, -1, 0);
    g[1] = g[4] = ITEM_WHEAT;
    CHECK_EQ_INT(makes(g, &n), BLOCK_AIR);
    /* The new recipes at the blk- group's end: 31 then, 35 now (dye-: 53,
     * with 15 wool recipes out and the dyes' 33 in before these four). */
    CHECK_EQ_INT(recipe_blk_count(), 53 + 6 + recipe_more_count() + 4 + recipe_play_count()); /* BLK-18: four flower dyes */ /* circ-: its 5 after these; mel-: the pumpkin seeds among them */
    CHECK_EQ_INT(recipe_blk_at(recipe_blk_count() - 6) != NULL &&
                 recipe_blk_at(recipe_blk_count() - 6)->out == ITEM_IRON_INGOT, 1);
}

void test_itm(void)
{
    check_ids();
    check_blocks();
    check_tiles_and_lists();
    check_web_drops();
    check_animal_drops();
    check_recipes();
}
