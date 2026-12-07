#include <stdint.h>
#include <string.h>

#include "block.h"
#include "blocktex.h"
#include "chunk.h"
#include "chunk_state.h"
#include "craft_list.h"
#include "furnace.h"
#include "item.h"
#include "mapcolor.h"
#include "mine.h"
#include "recipe.h"
#include "save.h"
#include "save_shape.h"
#include "sfx.h"
#include "shape.h"
#include "test.h"
#include "tool.h"

/* shp-: the shaped blocks (shape.h): stairs and slabs of four materials,
 * the oak trapdoor, fence and gate and the glass pane. Their ids, what
 * they are made of, their states, boxes and links, recipes, drops and
 * saving. In the world (placing, opening, walking, drawing):
 * test_shape_world.c. */

static Chunk s_a, s_b;
static uint8_t s_file[SAVE_CHUNK_FILE_MAX];

static void shape_ids(void)
{
    static const int k_kind[12] = { SHAPE_STAIRS, SHAPE_STAIRS, SHAPE_STAIRS, SHAPE_STAIRS,
                                    SHAPE_SLAB,   SHAPE_SLAB,   SHAPE_SLAB,   SHAPE_SLAB,
                                    SHAPE_TRAPDOOR, SHAPE_FENCE, SHAPE_GATE, SHAPE_PANE };
    static const int k_base[12] = { BLOCK_PLANKS, BLOCK_COBBLESTONE, BLOCK_STONE, BLOCK_SANDSTONE,
                                    BLOCK_PLANKS, BLOCK_COBBLESTONE, BLOCK_STONE, BLOCK_SANDSTONE,
                                    BLOCK_PLANKS, BLOCK_PLANKS, BLOCK_PLANKS, BLOCK_GLASS };
    int b, i, shaped = 0, f;

    CHECK_EQ_INT(BLOCK_OAK_STAIRS, BLOCK_SIGN_NORTH + 1); /* saved ids: only ever at the end */
    CHECK_EQ_INT(BLOCK_GLASS_PANE, BLOCK_OAK_STAIRS + 11);
    CHECK_EQ_INT(BLOCK_GLASS_PANE < BLOCK_COUNT, 1);
    for (i = 0; i < 12; i++) {
        b = BLOCK_OAK_STAIRS + i;
        CHECK_EQ_INT(shape_kind(b), k_kind[i]);
        CHECK_EQ_INT(shape_base(b), k_base[i]);
        CHECK_EQ_INT(block_solid(b), 1);  /* water stays out, a torch stands on it */
        CHECK_EQ_INT(block_opaque(b), 0); /* it hides nothing beside it */
        CHECK_EQ_INT(block_unturned(b), b); /* one id, its turn in the state */
        CHECK_EQ_INT(block_turned(b, 2.0f), b);
        for (f = 0; f < FACE_COUNT; f++) /* its material's tiles; the trapdoor its own */
            CHECK_EQ_INT(block_face_tile(b, f),
                         b == BLOCK_OAK_TRAPDOOR ? TILE_TRAPDOOR : block_face_tile(k_base[i], f));
    }
    for (b = -3; b < 300; b++) {
        shaped += shape_kind(b) != SHAPE_NONE;
        if (b == BLOCK_PISTON_HEAD || b == BLOCK_STICKY_HEAD) /* BUILD-5: drawn and mined as its piston */
            CHECK_EQ_INT(shape_kind(b) == SHAPE_HEAD && shape_base(b) == block_unturned(b), 1);
        else if (b == BLOCK_BANNER || b == BLOCK_ITEM_FRAME) /* BUILD-4: its own boxes, cut from nothing */
            CHECK_EQ_INT(shape_kind(b) == SHAPE_DECO && shape_base(b) == b, 1);
        else if (b == BLOCK_SNOW_LAYER) /* WORLD-3: layers, mined as snow */
            CHECK_EQ_INT(shape_kind(b) == SHAPE_LAYER && shape_base(b) == BLOCK_SNOW, 1);
        else if ((b < BLOCK_OAK_STAIRS || b > BLOCK_GLASS_PANE) && !block_is_circ_part(b))
            CHECK_EQ_INT(shape_kind(b) == SHAPE_NONE && shape_base(b) == b, 1);
        else if (block_is_circ_part(b)) /* circ-: its own boxes, cut from nothing */
            CHECK_EQ_INT(shape_kind(b) == SHAPE_CIRC && shape_base(b) == b, 1);
    }
    CHECK_EQ_INT(shaped, 12 + 5 + 2 + 2 + 1); /* BUILD-4: banner, item frame; WORLD-3: the snow layer */
    CHECK_EQ_INT(shape_opens(BLOCK_OAK_TRAPDOOR) + shape_opens(BLOCK_OAK_FENCE_GATE), 2);
    CHECK_EQ_INT(shape_opens(BLOCK_OAK_FENCE) + shape_opens(BLOCK_OAK_SLAB) + shape_opens(BLOCK_DOOR), 0);
    /* The material table: each stairs and slab once, cut from its base. */
    CHECK_EQ_INT(shape_materials(), 4);
    for (i = 0; i < shape_materials(); i++) {
        int base, stairs, slab;

        shape_material(i, &base, &stairs, &slab);
        CHECK_EQ_INT(shape_kind(stairs) == SHAPE_STAIRS && shape_kind(slab) == SHAPE_SLAB, 1);
        CHECK_EQ_INT(shape_base(stairs) == base && shape_base(slab) == base, 1);
        CHECK_EQ_INT(shape_slab_of(base), slab);
    }
    CHECK_EQ_INT(shape_slab_of(BLOCK_DIRT), -1);
    CHECK_EQ_INT(TILE_TRAPDOOR, 138); /* the one new tile, in the free range */
}

/* Like what it is cut from: break time, tool, sound, map colour, fuel;
 * drops itself (a pane nothing, as glass). */
static void shape_material_rules(void)
{
    int b, rgb[3], base_rgb[3];

    for (b = BLOCK_OAK_STAIRS; b <= BLOCK_GLASS_PANE; b++) {
        int base = shape_base(b);

        CHECK_EQ_INT(mine_time(b) == mine_time(base), 1);
        CHECK_EQ_INT(tool_wants(b), tool_wants(base));
        CHECK_EQ_INT(tool_needed(b), tool_needed(base));
        CHECK_EQ_INT(sfx_material(b), sfx_material(base));
        map_block_rgb(b, rgb);
        map_block_rgb(base, base_rgb);
        CHECK_EQ_INT(memcmp(rgb, base_rgb, sizeof rgb), 0);
        CHECK_EQ_INT(item_drop_of(b), b == BLOCK_GLASS_PANE ? BLOCK_AIR : b);
        CHECK_EQ_INT(furnace_fuel_ms(b), base != BLOCK_PLANKS ? 0 : b == BLOCK_OAK_SLAB ? 7500 : 15000);
    }
    CHECK_EQ_INT(tool_wants(BLOCK_STONE_STAIRS), TOOL_PICKAXE);
    CHECK_EQ_INT(tool_needed(BLOCK_COBBLE_SLAB), 1);
    CHECK_EQ_INT(tool_wants(BLOCK_OAK_FENCE), TOOL_AXE);
    CHECK_EQ_INT(sfx_material(BLOCK_OAK_TRAPDOOR), SFX_WOOD);
    CHECK_EQ_INT(sfx_material(BLOCK_SANDSTONE_SLAB), SFX_STONE);
}

/* Which way and which half, from the player's look and the aim. */
static void shape_states(void)
{
    static const int k_front[4] = { FACE_POS_X, FACE_POS_Z, FACE_NEG_X, FACE_NEG_Z };
    int k;

    for (k = 0; k < 4; k++) {
        float yaw = (float)k * 1.5707963f + 0.1f;
        int turn = block_turned(BLOCK_CHEST, yaw) - BLOCK_CHEST; /* as a chest faces */

        CHECK_EQ_INT(shape_place_state(BLOCK_OAK_STAIRS, yaw, FACE_POS_Y, 0.5f), turn);
        CHECK_EQ_INT(shape_place_state(BLOCK_STONE_STAIRS, yaw, FACE_NEG_Y, 0.5f), turn | SHAPE_TOP);
        CHECK_EQ_INT(shape_place_state(BLOCK_OAK_STAIRS, yaw, FACE_POS_X, 0.7f), turn | SHAPE_TOP);
        CHECK_EQ_INT(shape_place_state(BLOCK_OAK_STAIRS, yaw, FACE_POS_X, 0.3f), turn);
        CHECK_EQ_INT(shape_place_state(BLOCK_OAK_TRAPDOOR, yaw, FACE_NEG_Z, 0.8f), turn | SHAPE_TOP);
        CHECK_EQ_INT(shape_place_state(BLOCK_OAK_FENCE_GATE, yaw, FACE_NEG_Y, 0.8f), turn); /* no half */
        CHECK_EQ_INT(shape_place_state(BLOCK_GLASS_PANE, yaw, FACE_POS_Y, 0.8f), turn);
        CHECK_EQ_INT(shape_place_state(BLOCK_OAK_FENCE, yaw, FACE_NEG_Y, 0.8f), 0); /* no turn */
        CHECK_EQ_INT(shape_front(turn), k_front[turn]);
    }
    /* A slab: no turn; the top half against a bottom face or high on a side. */
    CHECK_EQ_INT(shape_place_state(BLOCK_OAK_SLAB, 1.0f, FACE_POS_Y, 0.9f), 0);
    CHECK_EQ_INT(shape_place_state(BLOCK_OAK_SLAB, 1.0f, FACE_NEG_Y, 0.1f), SHAPE_TOP);
    CHECK_EQ_INT(shape_place_state(BLOCK_OAK_SLAB, 1.0f, FACE_NEG_Z, 0.6f), SHAPE_TOP);
    CHECK_EQ_INT(shape_place_state(BLOCK_OAK_SLAB, 1.0f, FACE_NEG_Z, 0.4f), 0);
}

/* The union of a block's boxes, sampled at the middles of a 16-cube grid:
 * how many of the 4096 sixteenths it fills. */
static int filled(const ShapeBox *b, int n, float top)
{
    int x, y, z, m, count = 0, rows = (int)(top * 16.0f + 0.5f);

    for (y = 0; y < rows; y++)
        for (z = 0; z < 16; z++)
            for (x = 0; x < 16; x++) {
                float p[3] = { (x + 0.5f) / 16.0f, (y + 0.5f) / 16.0f, (z + 0.5f) / 16.0f };

                for (m = 0; m < n; m++)
                    if (p[0] > b[m].lo[0] && p[0] < b[m].hi[0] && p[1] > b[m].lo[1] && p[1] < b[m].hi[1] &&
                        p[2] > b[m].lo[2] && p[2] < b[m].hi[2])
                        break;
                count += m < n;
            }
    return count;
}

static bool inside(const ShapeBox *b, int n, float x, float y, float z)
{
    int m;

    for (m = 0; m < n; m++)
        if (x > b[m].lo[0] && x < b[m].hi[0] && y > b[m].lo[1] && y < b[m].hi[1] && z > b[m].lo[2] &&
            z < b[m].hi[2])
            return true;
    return false;
}

static void shape_bodies(void)
{
    ShapeBox b[SHAPE_BOXES_MAX];
    int k, n, all = (1 << FACE_POS_X) | (1 << FACE_NEG_X) | (1 << FACE_POS_Z) | (1 << FACE_NEG_Z);

    /* Stairs: three quarters of the cell; the high back opposite the front. */
    for (k = 0; k < 4; k++) {
        int f = shape_front(k);
        float fx = f == FACE_POS_X ? 0.9f : f == FACE_NEG_X ? 0.1f : 0.5f;
        float fz = f == FACE_POS_Z ? 0.9f : f == FACE_NEG_Z ? 0.1f : 0.5f;

        n = shape_boxes(BLOCK_OAK_STAIRS, k, 0, b);
        CHECK_EQ_INT(filled(b, n, 1.0f), 3072);
        CHECK_EQ_INT(inside(b, n, fx, 0.25f, fz), 1);         /* the low step at the front */
        CHECK_EQ_INT(inside(b, n, fx, 0.75f, fz), 0);
        CHECK_EQ_INT(inside(b, n, 1.0f - fx, 0.75f, 1.0f - fz), 1); /* the back, full height */
        n = shape_boxes(BLOCK_OAK_STAIRS, k | SHAPE_TOP, 0, b); /* upside down */
        CHECK_EQ_INT(inside(b, n, fx, 0.75f, fz) && !inside(b, n, fx, 0.25f, fz), 1);
        CHECK_EQ_INT(filled(b, n, 1.0f), 3072);
        /* A shut trapdoor at the bottom or top; open, it stands at the back. */
        n = shape_boxes(BLOCK_OAK_TRAPDOOR, k, 0, b);
        CHECK_EQ_INT(filled(b, n, 1.0f), 16 * 16 * 3);
        CHECK_EQ_INT(inside(b, n, 0.5f, 0.1f, 0.5f), 1);
        n = shape_boxes(BLOCK_OAK_TRAPDOOR, k | SHAPE_TOP, 0, b);
        CHECK_EQ_INT(inside(b, n, 0.5f, 0.9f, 0.5f) && !inside(b, n, 0.5f, 0.1f, 0.5f), 1);
        n = shape_boxes(BLOCK_OAK_TRAPDOOR, k | SHAPE_OPEN, 0, b);
        CHECK_EQ_INT(inside(b, n, 1.0f - fx, 0.5f, 1.0f - fz), 1);
        CHECK_EQ_INT(inside(b, n, 0.5f, 0.1f, 0.5f) || inside(b, n, fx, 0.5f, fz), 0);
        /* A gate: shut, across its cell and fence high; open, nothing. */
        n = shape_boxes(BLOCK_OAK_FENCE_GATE, k, 0, b);
        CHECK_EQ_INT(inside(b, n, 0.5f, 1.4f, 0.5f) && inside(b, n, 0.5f, 0.2f, 0.5f), 1);
        CHECK_EQ_INT(inside(b, n, fx, 0.5f, fz), 0);
        CHECK_EQ_INT(shape_boxes(BLOCK_OAK_FENCE_GATE, k | SHAPE_OPEN, 0, b), 0);
    }
    /* Slabs: half a cell, bottom or top. */
    n = shape_boxes(BLOCK_STONE_SLAB, 0, 0, b);
    CHECK_EQ_INT(filled(b, n, 1.0f), 2048);
    CHECK_EQ_INT(inside(b, n, 0.5f, 0.4f, 0.5f) && !inside(b, n, 0.5f, 0.6f, 0.5f), 1);
    n = shape_boxes(BLOCK_STONE_SLAB, SHAPE_TOP | 3, 0, b);
    CHECK_EQ_INT(inside(b, n, 0.5f, 0.6f, 0.5f) && !inside(b, n, 0.5f, 0.4f, 0.5f), 1);
    /* A fence: a post up to 1.5; an arm to each side it joins. */
    n = shape_boxes(BLOCK_OAK_FENCE, 0, 0, b);
    CHECK_EQ_INT(n, 1);
    CHECK_EQ_INT(inside(b, n, 0.5f, 1.45f, 0.5f) && !inside(b, n, 0.5f, 1.55f, 0.5f), 1);
    CHECK_EQ_INT(inside(b, n, 0.9f, 0.5f, 0.5f), 0);
    n = shape_boxes(BLOCK_OAK_FENCE, 0, 1 << FACE_POS_X, b);
    CHECK_EQ_INT(inside(b, n, 0.95f, 1.2f, 0.5f) && !inside(b, n, 0.05f, 1.2f, 0.5f), 1);
    CHECK_EQ_INT(shape_boxes(BLOCK_OAK_FENCE, 0, all, b), 5);
    CHECK_EQ_INT(shape_parts(BLOCK_OAK_FENCE, 0, all, b), SHAPE_BOXES_MAX); /* drawn: two rails a side */
    /* A pane: a thin post; joined, a sheet edge to edge. */
    n = shape_boxes(BLOCK_GLASS_PANE, 0, (1 << FACE_POS_Z) | (1 << FACE_NEG_Z), b);
    CHECK_EQ_INT(inside(b, n, 0.5f, 0.5f, 0.02f) && inside(b, n, 0.5f, 0.5f, 0.98f), 1);
    CHECK_EQ_INT(inside(b, n, 0.2f, 0.5f, 0.5f), 0);
    for (k = 0; k < 3; k++) /* never more than drawn or held allow */
        CHECK_EQ_INT(shape_item(BLOCK_OAK_STAIRS + 9 + k, b) <= SHAPE_ITEM_BOXES, 1);
    CHECK_EQ_INT(shape_item(BLOCK_DIRT, b), 0);
}

static void shape_joins(void)
{
    int nb[FACE_COUNT], f, x2 = (1 << FACE_POS_X) | (1 << FACE_NEG_X);
    int z2 = (1 << FACE_POS_Z) | (1 << FACE_NEG_Z);

    for (f = 0; f < FACE_COUNT; f++)
        nb[f] = BLOCK_AIR;
    CHECK_EQ_INT(shape_links(BLOCK_OAK_FENCE, 0, nb), 0);
    CHECK_EQ_INT(shape_links(BLOCK_GLASS_PANE, 0, nb), z2); /* alone: across its front (+x) */
    CHECK_EQ_INT(shape_links(BLOCK_GLASS_PANE, 1, nb), x2);
    nb[FACE_POS_X] = BLOCK_OAK_FENCE;
    nb[FACE_NEG_X] = BLOCK_OAK_FENCE_GATE;
    nb[FACE_POS_Z] = BLOCK_STONE;
    nb[FACE_NEG_Z] = BLOCK_GLASS_PANE;
    nb[FACE_POS_Y] = BLOCK_STONE; /* never up or down */
    CHECK_EQ_INT(shape_links(BLOCK_OAK_FENCE, 0, nb), x2 | (1 << FACE_POS_Z));
    CHECK_EQ_INT(shape_links(BLOCK_GLASS_PANE, 0, nb), z2);
    nb[FACE_POS_X] = BLOCK_GLASS;
    nb[FACE_NEG_X] = BLOCK_OAK_SLAB; /* a fence: not to glass or a slab; a pane: to glass */
    CHECK_EQ_INT(shape_links(BLOCK_OAK_FENCE, 0, nb), 1 << FACE_POS_Z);
    CHECK_EQ_INT(shape_links(BLOCK_GLASS_PANE, 0, nb), z2 | (1 << FACE_POS_X));
    CHECK_EQ_INT(shape_links(BLOCK_OAK_STAIRS, 0, nb), 0);
}

/* The states kept beside the chunk: sorted, dropped with their block,
 * saved after the runs, and a file with none (an old one) loads. */
static void shape_saving(void)
{
    size_t n, n0;
    int x, i;

    chunk_clear(&s_a);
    CHECK_EQ_INT(chunk_state(&s_a, 3, 4, 5), 0);
    CHECK_EQ_INT(chunk_state_set(&s_a, 3, 4, 5, 7), 1);
    CHECK_EQ_INT(chunk_state_set(&s_a, 1, 4, 5, 2), 1);
    CHECK_EQ_INT(chunk_state_set(&s_a, 3, 4, 5, 9), 1); /* changed, not added */
    CHECK_EQ_INT(s_a.state_n, 2);
    CHECK_EQ_INT(chunk_state(&s_a, 3, 4, 5) * 10 + chunk_state(&s_a, 1, 4, 5), 92);
    CHECK_EQ_INT(chunk_state_set(&s_a, 16, 4, 5, 1) + chunk_state_set(&s_a, 0, -1, 0, 1), 0);
    CHECK_EQ_INT(chunk_state_set(&s_a, 0, 0, 0, 256) + chunk_state_set(&s_a, 0, 0, 0, -1), 0);
    chunk_set(&s_a, 3, 4, 5, BLOCK_STONE); /* a new block: its state goes */
    CHECK_EQ_INT(chunk_state(&s_a, 3, 4, 5), 0);
    CHECK_EQ_INT(chunk_state_set(&s_a, 1, 4, 5, 0), 1);
    chunk_clear(&s_b);
    chunk_set(&s_b, 3, 4, 5, BLOCK_STONE);
    CHECK_EQ_INT(memcmp(&s_a, &s_b, sizeof s_a), 0); /* gone leaves no trace */
    /* Full: a new cell is refused, an old one still changes. */
    chunk_clear(&s_a);
    for (i = 0; i < CHUNK_STATE_MAX; i++)
        CHECK_EQ_INT(chunk_state_set(&s_a, i % 16, 10 + i / 16, 0, 1 + i % 15), 1);
    CHECK_EQ_INT(chunk_state_set(&s_a, 0, 0, 1, 3), 0);
    CHECK_EQ_INT(chunk_state_set(&s_a, 5, 10, 0, 3), 1);
    CHECK_EQ_INT(chunk_state(&s_a, 5, 10, 0), 3);

    /* Saved and loaded with the blocks. */
    chunk_clear(&s_a);
    for (x = 0; x < 16; x++) {
        chunk_set(&s_a, x, 9, 2, BLOCK_OAK_STAIRS);
        chunk_state_set(&s_a, x, 9, 2, (x & 3) | (x & 4));
    }
    chunk_set(&s_a, 4, 60, 7, BLOCK_OAK_TRAPDOOR);
    chunk_state_set(&s_a, 4, 60, 7, SHAPE_OPEN | SHAPE_TOP | 2);
    n = save_chunk_pack(&s_a, 3, -2, s_file);
    memset(&s_b, 0x5A, sizeof s_b);
    CHECK_EQ_INT(save_chunk_unpack(s_file, (long)n, 3, -2, &s_b), 1);
    CHECK_EQ_INT(memcmp(&s_a.blocks, &s_b.blocks, sizeof s_a.blocks), 0);
    CHECK_EQ_INT(s_b.state_n, 15); /* x 0 and 8 have state 0: not kept */
    CHECK_EQ_INT(chunk_state(&s_b, 4, 60, 7), SHAPE_OPEN | SHAPE_TOP | 2);
    CHECK_EQ_INT(chunk_state(&s_b, 7, 9, 2), 7);
    /* With no states the file is as before shp- (the section left out), so
     * every old file is one of these: it loads, with none. */
    for (x = 0; x < 16; x++)
        chunk_state_set(&s_a, x, 9, 2, 0);
    chunk_state_set(&s_a, 4, 60, 7, 0);
    n0 = save_chunk_pack(&s_a, 3, -2, s_file);
    CHECK_EQ_INT((int)(n - n0), 2 + 3 * 15);
    memset(&s_b, 0x5A, sizeof s_b);
    CHECK_EQ_INT(save_chunk_unpack(s_file, (long)n0, 3, -2, &s_b), 1);
    CHECK_EQ_INT(memcmp(&s_a.blocks, &s_b.blocks, sizeof s_a.blocks), 0); /* (biomes are not saved) */
    CHECK_EQ_INT(s_b.state_n == 0 && memcmp(s_a.state_at, s_b.state_at, sizeof s_a.state_at) == 0, 1);
    CHECK_EQ_INT(memcmp(s_a.state_val, s_b.state_val, sizeof s_a.state_val), 0);
    /* A bad section: refused. */
    {
        uint8_t sec[8] = { 2, 0, 5, 0, 1, 4, 0, 1 }; /* cells 5 then 4: not rising */

        CHECK_EQ_INT(save_state_unpack(sec, 8, &s_b), 0);
        sec[2] = 3;
        CHECK_EQ_INT(save_state_unpack(sec, 8, &s_b), 1);
        CHECK_EQ_INT(save_state_unpack(sec, 7, &s_b), 0); /* short */
        sec[7] = 0;
        CHECK_EQ_INT(save_state_unpack(sec, 8, &s_b), 0); /* a state of 0 */
        sec[7] = 1;
        sec[0] = 0;
        CHECK_EQ_INT(save_state_unpack(sec, 2, &s_b), 0); /* none, but a section */
        CHECK_EQ_INT(save_state_unpack(sec, 0, &s_b) && s_b.state_n == 0, 1);
    }
}

/* Made at a crafting table, each from its material (the table makes a
 * new material's too). */
static void shape_recipes(void)
{
    int i, g[CRAFT_CELLS], base, stairs, slab, made = 0;
    const Recipe *r;

    CHECK_EQ_INT(recipe_shape_count(), 2 * shape_materials() + 4);
    CHECK_EQ_INT(recipe_count() <= CRAFT_LIST_ALL, 1);
    for (i = 0; i < recipe_shape_count(); i++)
        CHECK_EQ_INT(recipe_shape_at(i) == recipe_at(recipe_count() - recipe_blk_count() - recipe_shape_count() + i), 1);
    for (i = 0; i < shape_materials(); i++) {
        shape_material(i, &base, &stairs, &slab);
        memset(g, 0, sizeof g);
        g[0] = g[3] = g[4] = g[6] = g[7] = g[8] = base; /* a staircase */
        r = recipe_match(g);
        made += r != NULL && r->out == stairs && r->n == 4;
        memset(g, 0, sizeof g);
        g[2] = g[5] = g[4] = g[8] = g[7] = g[6] = base; /* the other way round */
        r = recipe_match(g);
        made += r != NULL && r->out == stairs;
        memset(g, 0, sizeof g);
        g[3] = g[4] = g[5] = base; /* a row */
        r = recipe_match(g);
        made += r != NULL && r->out == slab && r->n == 6;
    }
    CHECK_EQ_INT(made, 3 * shape_materials());
    memset(g, 0, sizeof g);
    g[3] = g[4] = g[5] = g[6] = g[7] = g[8] = BLOCK_PLANKS;
    r = recipe_match(g);
    CHECK_EQ_INT(r != NULL && r->out == BLOCK_OAK_TRAPDOOR && r->n == 2, 1);
    g[4] = g[7] = ITEM_STICK;
    r = recipe_match(g);
    CHECK_EQ_INT(r != NULL && r->out == BLOCK_OAK_FENCE && r->n == 3, 1);
    g[3] = g[5] = g[6] = g[8] = ITEM_STICK;
    g[4] = g[7] = BLOCK_PLANKS;
    r = recipe_match(g);
    CHECK_EQ_INT(r != NULL && r->out == BLOCK_OAK_FENCE_GATE && r->n == 1, 1);
    for (i = 3; i < 9; i++)
        g[i] = BLOCK_GLASS;
    r = recipe_match(g);
    CHECK_EQ_INT(r != NULL && r->out == BLOCK_GLASS_PANE && r->n == 16, 1);
}

/* The hotbar picture's outline, seen from the side. */
static void shape_icons(void)
{
    CHECK_EQ_INT(shape_icon_texel(BLOCK_OAK_STAIRS, 2, 2) * 4 + shape_icon_texel(BLOCK_OAK_STAIRS, 12, 2) * 2 +
                     shape_icon_texel(BLOCK_OAK_STAIRS, 2, 12), 3);
    CHECK_EQ_INT(shape_icon_texel(BLOCK_STONE_SLAB, 5, 4) * 2 + shape_icon_texel(BLOCK_STONE_SLAB, 5, 12), 1);
    CHECK_EQ_INT(shape_icon_texel(BLOCK_OAK_FENCE, 7, 2) * 4 + shape_icon_texel(BLOCK_OAK_FENCE, 7, 5) * 2 +
                     shape_icon_texel(BLOCK_OAK_FENCE, 3, 1), 3);
    CHECK_EQ_INT(shape_icon_texel(BLOCK_OAK_FENCE_GATE, 7, 1) * 4 + shape_icon_texel(BLOCK_OAK_FENCE_GATE, 1, 8) * 2 +
                     shape_icon_texel(BLOCK_OAK_FENCE_GATE, 7, 8), 3);
    CHECK_EQ_INT(shape_icon_texel(BLOCK_OAK_TRAPDOOR, 0, 0) && shape_icon_texel(BLOCK_GLASS_PANE, 0, 0) &&
                     shape_icon_texel(BLOCK_DIRT, 0, 0), 1);
}

void test_shaped(void)
{
    shape_icons();
    shape_ids();
    shape_material_rules();
    shape_states();
    shape_bodies();
    shape_joins();
    shape_saving();
    shape_recipes();
}
