#include <string.h>

#include "block.h"
#include "blocktex.h"
#include "craft_list.h"
#include "dye.h"
#include "furnace.h"
#include "item.h"
#include "mapcolor.h"
#include "mesh.h"
#include "mine.h"
#include "recipe.h"
#include "sfx.h"
#include "test.h"
#include "tool.h"
#include "xp.h"

/* dye- group (steve, 12-01): Minecraft Java's 16 dyes. Sources: the four
 * old flowers and lily of the valley, the ink sac, cocoa beans, lapis
 * lazuli, a cactus smelted. Mixes: two dyes make two, magenta four from
 * blue, two red and white. A dye and white wool make that wool, shapeless;
 * the old flower wool recipes are gone. Lapis ore, the cocoa pod and the
 * lily are blocks at block.h's end; the items after ITEM_IRON_ENCH_END.
 * Drops, placing and saving: test_dye_use.c; worldgen: test_dye_gen.c. */

#define DYE(c) (ITEM_DYE_WHITE + (BLOCK_WOOL_##c - BLOCK_WOOL_WHITE))

static uint32_t s_atlas[BLOCKTEX_TEXELS];
static MeshVertex s_v[MESH_ITEM_VERTS];

/* What the grid makes, cells given as (cell, id) pairs, the rest air. */
static int makes(int n_in, const int *at, const int *id, int *n)
{
    int g[CRAFT_CELLS] = { 0 }, i;
    const Recipe *r;

    for (i = 0; i < n_in; i++)
        g[at[i]] = id[i];
    r = recipe_match(g);
    *n = r != NULL ? r->n : 0;
    return r != NULL ? r->out : BLOCK_AIR;
}

static int one(int id, int cell, int *n)
{
    return makes(1, &cell, &id, n);
}

static int two(int a, int b, int ca, int cb, int *n)
{
    int at[2] = { ca, cb }, id[2] = { a, b };

    return makes(2, at, id, n);
}

static void check_ids(void)
{
    int i, k, ok = 1;

    /* Blocks at the end: no saved id moves. */
    CHECK_EQ_INT(BLOCK_LAPIS_ORE, BLOCK_COBWEB + 1);
    CHECK_EQ_INT(BLOCK_COCOA, BLOCK_LAPIS_ORE + 1);
    CHECK_EQ_INT(BLOCK_COCOA_NORTH, BLOCK_COCOA + 3);
    CHECK_EQ_INT(BLOCK_LILY_OF_THE_VALLEY, BLOCK_COCOA_NORTH + 1);
    CHECK_EQ_INT(BLOCK_RED_ORE, BLOCK_COCOA_MID_NORTH + 1); /* cocoa-: the young pods come after the lily */
    CHECK_EQ_INT(BLOCK_RIFT, BLOCK_REPEATER + 1); /* circ-: the circuit group after them; und-: then the underworld group */
    CHECK_EQ_INT(BLOCK_COUNT <= 256, 1); /* a chunk keeps a byte a block */
    /* Items right after the iron tools' enchanted ids, counted from there. */
    CHECK_EQ_INT(ITEM_INK_SAC, ITEM_IRON_ENCH_END);
    CHECK_EQ_INT(ITEM_COCOA_BEANS, ITEM_INK_SAC + 1);
    CHECK_EQ_INT(ITEM_LAPIS_LAZULI, ITEM_INK_SAC + 2);
    CHECK_EQ_INT(ITEM_DYE_WHITE, ITEM_INK_SAC + 3);
    CHECK_EQ_INT(ITEM_DYE_END, ITEM_DYE_WHITE + DYE_COUNT);
    CHECK_EQ_INT(ITEM_END >= ITEM_DYE_END, 1); /* swd- group 2's enchanted swords come after (merge 12-01) */
    CHECK_EQ_INT(ITEM_END < ITEM_ID_BAD, 1);
    for (i = ITEM_INK_SAC; i < ITEM_DYE_END; i++)
        ok &= item_is(i) && item_slot_ok(i) && item_count_max(i) == 64 && item_tile(i) >= TILE_DYE_FIRST &&
              item_tile(i) < TILE_DYE_END && dye_is(i) == (i >= ITEM_DYE_WHITE);
    CHECK_EQ_INT(ok, 1);
    CHECK_EQ_INT(dye_is(ITEM_DYE_WHITE - 1) || dye_is(ITEM_DYE_END) || dye_is(BLOCK_WOOL_RED), 0);
    /* Each dye goes with its wool, in the wool's order; colours all differ. */
    for (i = 0; i < DYE_COUNT; i++) {
        CHECK_EQ_INT(dye_wool(ITEM_DYE_WHITE + i), BLOCK_WOOL_WHITE + i);
        for (k = 0; k < i; k++)
            ok &= dye_rgb(ITEM_DYE_WHITE + i) != dye_rgb(ITEM_DYE_WHITE + k);
    }
    CHECK_EQ_INT(ok, 1);
    CHECK_EQ_INT(dye_wool(ITEM_INK_SAC), BLOCK_AIR);
    CHECK_EQ_INT((int)dye_rgb(DYE(BLACK)), 0x1D1D21); /* Minecraft's own */
    CHECK_EQ_INT((int)dye_rgb(DYE(BLUE)), 0x3C44AA);
    CHECK_EQ_INT((int)dye_rgb(BLOCK_STONE), 0xFFFFFF);
    CHECK_EQ_INT(ITEM_DYE_GREEN, DYE(GREEN));
}

/* Each source alone, anywhere in the grid: one dye. */
static void check_sources(void)
{
    static const int k_src[8][2] = {
        { BLOCK_DANDELION, DYE(YELLOW) },      { BLOCK_POPPY, DYE(RED) },
        { BLOCK_BLUE_ORCHID, DYE(LIGHT_BLUE) }, { BLOCK_OXEYE_DAISY, DYE(LIGHT_GRAY) },
        { BLOCK_LILY_OF_THE_VALLEY, DYE(WHITE) }, { ITEM_INK_SAC, DYE(BLACK) },
        { ITEM_COCOA_BEANS, DYE(BROWN) },       { ITEM_LAPIS_LAZULI, DYE(BLUE) },
    };
    int i, c, n, ok = 1;

    for (i = 0; i < 8; i++)
        for (c = 0; c < CRAFT_CELLS; c++)
            ok &= one(k_src[i][0], c, &n) == k_src[i][1] && n == 1;
    CHECK_EQ_INT(ok, 1);
    /* Green: a cactus smelted, not crafted. */
    CHECK_EQ_INT(furnace_result(BLOCK_CACTUS), DYE(GREEN));
    CHECK_EQ_INT(one(BLOCK_CACTUS, 4, &n), BLOCK_AIR);
    CHECK_EQ_INT(one(ITEM_CHARCOAL, 4, &n), BLOCK_AIR);
    CHECK_EQ_INT(one(BLOCK_DIRT, 4, &n), BLOCK_AIR);
}

/* Two dyes mixed, either way round and in any two cells: two of the new. */
static void check_mixes(void)
{
    static const int k_mix[9][3] = {
        { DYE(RED), DYE(YELLOW), DYE(ORANGE) }, { DYE(RED), DYE(WHITE), DYE(PINK) },
        { DYE(GREEN), DYE(WHITE), DYE(LIME) },  { DYE(BLACK), DYE(WHITE), DYE(GRAY) },
        { DYE(GRAY), DYE(WHITE), DYE(LIGHT_GRAY) }, { DYE(BLUE), DYE(GREEN), DYE(CYAN) },
        { DYE(RED), DYE(BLUE), DYE(PURPLE) },   { DYE(BLUE), DYE(WHITE), DYE(LIGHT_BLUE) },
        { DYE(PURPLE), DYE(PINK), DYE(MAGENTA) },
    };
    static const int k_four[4] = { DYE(BLUE), DYE(RED), DYE(RED), DYE(WHITE) };
    int i, a, b, n, ok = 1, at[4] = { 0, 2, 6, 8 }, id[4];

    for (i = 0; i < 9; i++)
        for (a = 0; a < CRAFT_CELLS; a++)
            for (b = 0; b < CRAFT_CELLS; b++)
                if (a != b)
                    ok &= two(k_mix[i][0], k_mix[i][1], a, b, &n) == k_mix[i][2] && n == 2;
    CHECK_EQ_INT(ok, 1);
    /* Magenta: blue, two red and white, in any four cells: four. */
    for (i = 0; i < 4; i++) {
        for (a = 0; a < 4; a++)
            id[a] = k_four[(a + i) % 4];
        at[0] = i == 2 ? 4 : i; /* any cell not 2, 6 or 8 */
        CHECK_EQ_INT(makes(4, at, id, &n) == DYE(MAGENTA) && n == 4, 1);
    }
    id[0] = DYE(BLUE), id[1] = id[2] = id[3] = DYE(RED); /* three red, no white: nothing */
    CHECK_EQ_INT(makes(4, at, id, &n), BLOCK_AIR);
    /* Not mixes: one dye twice, a dye with a flower. */
    CHECK_EQ_INT(two(DYE(RED), DYE(RED), 0, 1, &n), BLOCK_AIR);
    CHECK_EQ_INT(two(DYE(RED), BLOCK_DANDELION, 0, 1, &n), BLOCK_AIR);
}

/* A dye and white wool, anywhere: one of that wool. The old recipes (a
 * flower, cactus, charcoal or dirt with white wool) make nothing now. */
static void check_wool(void)
{
    static const int k_old[6] = { BLOCK_POPPY, BLOCK_DANDELION, BLOCK_CACTUS, ITEM_CHARCOAL, BLOCK_DIRT,
                                  BLOCK_BLUE_ORCHID };
    int i, a, n, ok = 1, three[3] = { 0, 1, 2 }, id[3];

    for (i = 1; i < DYE_COUNT; i++)
        for (a = 0; a < CRAFT_CELLS; a++)
            ok &= two(ITEM_DYE_WHITE + i, BLOCK_WOOL_WHITE, a, (a + 4) % CRAFT_CELLS, &n) == BLOCK_WOOL_WHITE + i &&
                  n == 1;
    CHECK_EQ_INT(ok, 1);
    CHECK_EQ_INT(two(DYE(WHITE), BLOCK_WOOL_WHITE, 0, 1, &n), BLOCK_AIR); /* white has nothing to do */
    for (i = 0; i < 6; i++)
        CHECK_EQ_INT(two(BLOCK_WOOL_WHITE, k_old[i], 0, 1, &n), BLOCK_AIR);
    id[0] = DYE(RED), id[1] = BLOCK_WOOL_WHITE, id[2] = BLOCK_WOOL_WHITE; /* one dye, one wool */
    CHECK_EQ_INT(makes(3, three, id, &n), BLOCK_AIR);
    /* Every coloured wool has exactly one recipe. */
    {
        int got[DYE_COUNT] = { 0 }, r;

        for (r = 0; r < recipe_count(); r++)
            if (recipe_at(r)->out > BLOCK_WOOL_WHITE && recipe_at(r)->out <= BLOCK_WOOL_BLACK)
                got[recipe_at(r)->out - BLOCK_WOOL_WHITE]++;
        for (i = 1; i < DYE_COUNT; i++)
            CHECK_EQ_INT(got[i], 1);
    }
    CHECK_EQ_INT(recipe_dye_count(), 8 + 9 + 1 + 15 + 4); /* BLK-18: four flower dyes */
    CHECK_EQ_INT(recipe_count() <= CRAFT_LIST_ALL, 1);
}

/* The new blocks' looks, mining, tools, sounds and map colours. */
static void check_blocks(void)
{
    int k, n, ok = 1;

    CHECK_EQ_INT(block_solid(BLOCK_LAPIS_ORE) && block_opaque(BLOCK_LAPIS_ORE) && block_is_ore(BLOCK_LAPIS_ORE), 1);
    CHECK_EQ_INT(block_face_tile(BLOCK_LAPIS_ORE, FACE_POS_Y), TILE_LAPIS_ORE);
    CHECK_EQ_INT(block_is_plant(BLOCK_LILY_OF_THE_VALLEY) && !block_solid(BLOCK_LILY_OF_THE_VALLEY), 1);
    CHECK_EQ_INT(block_face_tile(BLOCK_LILY_OF_THE_VALLEY, 0), TILE_LILY_OF_THE_VALLEY);
    for (k = 0; k < 4; k++) {
        int b = BLOCK_COCOA + k, f = block_cocoa_face(b);

        ok &= block_is_cocoa(b) && !block_solid(b) && !block_is_plant(b) && block_unturned(b) == BLOCK_COCOA;
        ok &= block_cocoa_facing(f) == b && f >= 0 && f != FACE_POS_Y && f != FACE_NEG_Y;
        ok &= block_face_tile(b, FACE_POS_X) == TILE_COCOA && sfx_material(b) == SFX_WOOD;
        ok &= tool_wants(b) == TOOL_AXE && tool_harvests(b, BLOCK_AIR) && mine_time(b) > 0.0f &&
              mine_time(b) < 0.5f;
        ok &= mesh_block(s_v, 0.0f, 0.0f, 0.0f, b) == MESH_COCOA_VERTS;
    }
    CHECK_EQ_INT(ok, 1);
    CHECK_EQ_INT(block_is_cocoa(BLOCK_COCOA - 1) || block_is_cocoa(BLOCK_LILY_OF_THE_VALLEY), 0);
    CHECK_EQ_INT(block_cocoa_facing(FACE_POS_Y) == BLOCK_AIR && block_cocoa_facing(FACE_NEG_Y) == BLOCK_AIR, 1);
    CHECK_EQ_INT(block_cocoa_face(BLOCK_LADDER), -1);
    /* Lapis ore: a stone pickaxe or better, as long as diamond ore by hand. */
    CHECK_EQ_INT(tool_wants(BLOCK_LAPIS_ORE), TOOL_PICKAXE);
    CHECK_EQ_INT(tool_tier_needed(BLOCK_LAPIS_ORE), tool_tier(ITEM_STONE_PICKAXE));
    CHECK_EQ_INT(tool_harvests(BLOCK_LAPIS_ORE, ITEM_WOOD_PICKAXE), 0);
    CHECK_EQ_INT(tool_harvests(BLOCK_LAPIS_ORE, BLOCK_AIR), 0);
    CHECK_EQ_INT(tool_harvests(BLOCK_LAPIS_ORE, ITEM_STONE_PICKAXE), 1);
    CHECK_EQ_INT(tool_harvests(BLOCK_LAPIS_ORE, ITEM_IRON_PICKAXE), 1);
    CHECK_NEAR(mine_time(BLOCK_LAPIS_ORE), mine_time(BLOCK_DIAMOND_ORE), 1e-6);
    CHECK_EQ_INT(sfx_material(BLOCK_LAPIS_ORE), SFX_STONE);
    CHECK_EQ_INT(xp_for_block(BLOCK_LAPIS_ORE), XP_ORE_LAPIS);
    CHECK_EQ_INT(sfx_material(BLOCK_LILY_OF_THE_VALLEY), sfx_material(BLOCK_POPPY));
    {
        int a[3], b[3];

        map_block_rgb(BLOCK_LAPIS_ORE, a);
        map_block_rgb(BLOCK_STONE, b);
        CHECK_EQ_INT(memcmp(a, b, sizeof a) != 0 && a[2] > a[0], 1); /* bluer than stone */
        map_block_rgb(BLOCK_COCOA_WEST, a);
        CHECK_EQ_INT(a[0] > a[2], 1); /* brown */
    }
    (void)n;
}

/* A pod's box: 1/16 off its log, 8/16 deep, 8/16 wide, 9/16 high. */
static void check_pod_mesh(void)
{
    int k, v, ok = 1;

    for (k = 0; k < 4; k++) {
        int b = BLOCK_COCOA + k, f = block_cocoa_face(b), dx = block_face_dx(f), dz = block_face_dz(f);
        float lo[3] = { 9, 9, 9 }, hi[3] = { -9, -9, -9 }, back;

        CHECK_EQ_INT(mesh_cocoa(s_v, 0.0f, 0.0f, 0.0f, b, false, 0.5f), MESH_COCOA_VERTS);
        for (v = 0; v < MESH_COCOA_VERTS; v++) {
            const float p[3] = { s_v[v].x, s_v[v].y, s_v[v].z };
            int a;

            for (a = 0; a < 3; a++) {
                lo[a] = p[a] < lo[a] ? p[a] : lo[a];
                hi[a] = p[a] > hi[a] ? p[a] : hi[a];
            }
            ok &= s_v[v].t == 0.5f;
        }
        /* the side towards the log (one step back from the way it faces) */
        back = dx > 0 ? lo[0] : dx < 0 ? 1.0f - hi[0] : dz > 0 ? lo[2] : 1.0f - hi[2];
        ok &= back > 0.06f && back < 0.07f;
        ok &= (dx != 0 ? hi[0] - lo[0] : hi[2] - lo[2]) == 0.5f;
        ok &= (dx != 0 ? hi[2] - lo[2] : hi[0] - lo[0]) == 0.5f;
        ok &= lo[1] == 3.0f / 16.0f && hi[1] == 12.0f / 16.0f;
    }
    CHECK_EQ_INT(ok, 1);
    CHECK_EQ_INT(mesh_cocoa(s_v, 0.0f, 0.0f, 0.0f, BLOCK_LOG, false, 0.0f), 0);
}

/* Every new tile drawn (no missing check), the cut-outs solid or clear. */
static void check_tiles(void)
{
    int t, x, y, ok = 1, blue = 0;

    blocktex_build(s_atlas);
    for (t = TILE_DYE_FIRST; t < TILE_DYE_END; t++) {
        int clear = 0, solid = 0;

        for (y = 0; y < BLOCKTEX_TILE; y++)
            for (x = 0; x < BLOCKTEX_TILE; x++) {
                uint32_t c = s_atlas[((t / BLOCKTEX_PER_ROW) * BLOCKTEX_TILE + y) * BLOCKTEX_SIZE +
                                     (t % BLOCKTEX_PER_ROW) * BLOCKTEX_TILE + x];

                ok &= c != 0xFF00FFFFu;
                ok &= (c & 0xFF) == 0 || (c & 0xFF) == 0xFF;
                clear += (c & 0xFF) == 0;
                solid += (c & 0xFF) == 0xFF;
                if (t == TILE_LAPIS_ORE)
                    blue += ((c >> 8) & 0xFF) > (c >> 24) + 60;
            }
        ok &= solid > 20 && (t == TILE_LAPIS_ORE ? clear == 0 : clear > 40);
    }
    CHECK_EQ_INT(ok, 1);
    CHECK_EQ_INT(blue >= 12, 1); /* the ore shows its lapis */
}

void test_dye(void)
{
    check_ids();
    check_sources();
    check_mixes();
    check_wool();
    check_blocks();
    check_pod_mesh();
    check_tiles();
}
