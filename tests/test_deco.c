#include "test.h"

#include <string.h>

#include "block.h"
#include "blocktex.h"
#include "box.h"
#include "deco.h"
#include "dropped.h"
#include "dye.h"
#include "gamemode.h"
#include "hotbar.h"
#include "item.h"
#include "mine.h"
#include "piston.h"
#include "recipe.h"
#include "save.h"
#include "save_boxes.h"
#include "shape.h"
#include "shape_mesh.h"
#include "shape_world.h"
#include "test_build2.h"
#include "tool.h"
#include "use.h"

/* BUILD-4: banners and item frames (deco.h): made, hung, dyed, a thing put
 * in and taken out, drawn, broken, saved and loaded. */

#define L 10 /* the stone floor's top */

static World s_w;
static Hotbar s_hb;
static Dropped s_d;
static uint8_t s_file[SAVE_CHUNK_FILE_MAX];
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

/* The cells the world told its watcher of (netplay.h sends each one). */
static int s_told;

static void told(void *ctx, const struct World *w, int x, int y, int z)
{
    (void)ctx;
    (void)w;
    s_told += x == 2 && y == L + 1 && z == 2;
}

static const WorldWatch k_watch = { told, NULL, NULL };

static void floor_world(void)
{
    int x, z;

    test_world_cleared(&s_w);
    for (z = 0; z < 8; z++)
        for (x = 0; x < 8; x++)
            world_set(&s_w, x, L, z, BLOCK_STONE);
    dropped_init(&s_d);
}

static void held(int id, int n)
{
    hotbar_init(&s_hb);
    s_hb.chosen = 0;
    s_hb.block[0] = id;
    s_hb.count[0] = n;
}

static void crafted(void)
{
    int W = BLOCK_WOOL_WHITE, S = ITEM_STICK, N = BLOCK_AIR;
    int banner[CRAFT_CELLS] = { W, W, W, W, W, W, N, S, N };
    int frame[CRAFT_CELLS] = { S, S, S, S, ITEM_LEATHER, S, S, S, S };
    const Recipe *r = recipe_match(banner);

    CHECK_EQ_INT(r != NULL && r->out == BLOCK_BANNER, 1);
    r = recipe_match(frame);
    CHECK_EQ_INT(r != NULL && r->out == BLOCK_ITEM_FRAME, 1);
}

/* Hung facing out of the face it was put against; on a top, toward the
 * player; thin against the side behind it; walked through. */
static void hung(void)
{
    ShapeBox b[SHAPE_BOXES_MAX];
    int n, i;

    CHECK_EQ_INT(shape_kind(BLOCK_BANNER) == SHAPE_DECO && shape_kind(BLOCK_ITEM_FRAME) == SHAPE_DECO, 1);
    CHECK_EQ_INT(shape_front(deco_place_state(FACE_POS_X, 3)), FACE_POS_X);
    CHECK_EQ_INT(shape_front(deco_place_state(FACE_NEG_Z, 0)), FACE_NEG_Z);
    CHECK_EQ_INT(shape_front(deco_place_state(FACE_POS_Y, 1)), FACE_POS_Z);
    CHECK_EQ_INT(shape_place_state(BLOCK_ITEM_FRAME, 0.0f, FACE_NEG_X, 0.5f), deco_place_state(FACE_NEG_X, 0));
    n = shape_parts(BLOCK_ITEM_FRAME, deco_place_state(FACE_NEG_X, 0), 0, b); /* on a wall at +x */
    CHECK_EQ_INT(n, 1);
    CHECK_NEAR(b[0].hi[0], 1.0f, 0.001f);
    CHECK_NEAR(b[0].lo[0], 15.0f / 16.0f, 0.001f);
    n = shape_parts(BLOCK_BANNER, deco_place_state(FACE_POS_Z, 0), 0, b); /* on a wall at -z */
    CHECK_EQ_INT(n, 2);
    for (i = 0; i < n; i++) /* its bar against the wall, its cloth 1/16 out under it */
        CHECK_EQ_INT(b[i].lo[2] < 1.0f / 16.0f + 0.001f && b[i].hi[2] <= 2.0f / 16.0f + 0.001f, 1);
    CHECK_EQ_INT(shape_item(BLOCK_BANNER, b) > 0 && shape_item(BLOCK_ITEM_FRAME, b) > 0, 1); /* held, drawn */
    CHECK_EQ_INT(shape_boxes(BLOCK_BANNER, 0, 0, b), 0);
    CHECK_EQ_INT(shape_boxes(BLOCK_ITEM_FRAME, 0, 0, b), 0);
    CHECK_EQ_INT(block_solid(BLOCK_BANNER) && !block_opaque(BLOCK_ITEM_FRAME), 1);
}

/* A dye dyes a banner, one used up; its turn kept; drawn in that colour. */
static void dyed(void)
{
    const Chunk *c;
    MeshVertex v[SHAPE_MESH_VERTS];
    float rgb[3];
    int s, n;

    floor_world();
    world_set_shape(&s_w, 2, L + 1, 2, BLOCK_BANNER, deco_place_state(FACE_NEG_X, 0));
    held(ITEM_DYE_WHITE + 14, 3); /* red, wool's order */
    world_set_watch(&s_w, &k_watch);
    s_told = 0;
    CHECK_EQ_INT(deco_use(&s_w, &s_hb, true, &s_d, 2, L + 1, 2), 1);
    world_set_watch(&s_w, NULL);
    CHECK_EQ_INT(s_told, 1); /* its state alone changed, told: on a server it goes as an edit */
    s = world_shape_state(&s_w, 2, L + 1, 2);
    CHECK_EQ_INT(deco_dye_of(s), 14);
    CHECK_EQ_INT(shape_front(s), FACE_NEG_X);
    CHECK_EQ_INT(s_hb.count[0], 2);
    CHECK_EQ_INT(deco_use(&s_w, &s_hb, true, &s_d, 2, L + 1, 2), 0); /* red already */
    CHECK_EQ_INT(s_hb.count[0], 2);
    held(BLOCK_DIRT, 5);
    CHECK_EQ_INT(deco_use(&s_w, &s_hb, true, &s_d, 2, L + 1, 2), 0); /* no dye */
    held(ITEM_DYE_WHITE + 11, 1); /* blue, in creative: none used */
    CHECK_EQ_INT(deco_use(&s_w, &s_hb, false, &s_d, 2, L + 1, 2), 1);
    CHECK_EQ_INT(s_hb.count[0], 1);
    s = world_shape_state(&s_w, 2, L + 1, 2);
    deco_tint(BLOCK_BANNER, s, rgb);
    CHECK_EQ_INT(rgb[2] > rgb[0], 1);
    c = world_chunk(&s_w, 0, 0);
    n = shape_mesh_cell(c, NULL, 2, L + 1, 2, 0, v, 0.0f, 0.0f, 0.0f);
    CHECK_EQ_INT(n > 0, 1);
    CHECK_EQ_INT(v[0].b > v[0].r, 1); /* blue cloth */
    CHECK_NEAR(v[0].b / v[0].r, rgb[2] / rgb[0], 0.01f);
}

/* A thing into a frame and out again, dropped; a tool whole; drawn. */
static void framed(void)
{
    MeshVertex v[DECO_MESH_VERTS];
    float uv[4];
    int n0, i;

    floor_world();
    world_set_shape(&s_w, 3, L + 1, 3, BLOCK_ITEM_FRAME, deco_place_state(FACE_POS_X, 0));
    held(BLOCK_AIR, 0);
    CHECK_EQ_INT(deco_use(&s_w, &s_hb, true, &s_d, 3, L + 1, 3), 0); /* nothing to put */
    CHECK_EQ_INT(deco_mesh_build(&s_w, 3.0f, L + 2.0f, 3.0f, v), 0);
    held(ITEM_APPLE, 4);
    CHECK_EQ_INT(deco_use(&s_w, &s_hb, true, &s_d, 3, L + 1, 3), 1);
    CHECK_EQ_INT(deco_frame_item(&s_w, 3, L + 1, 3), ITEM_APPLE);
    CHECK_EQ_INT(s_hb.count[0], 3);
    CHECK_EQ_INT(deco_mesh_build(&s_w, 3.0f, L + 2.0f, 3.0f, v), MESH_FACE_VERTS);
    blocktex_tile_uv(item_tile(ITEM_APPLE), uv);
    for (i = 0; i < MESH_FACE_VERTS; i++) {
        CHECK_EQ_INT(v[i].u >= uv[0] - 0.0001f && v[i].u <= uv[2] + 0.0001f, 1);
        CHECK_NEAR(v[i].x, 3.0f + 1.0f / 16.0f + DECO_LIFT, 0.001f); /* on the board, out from it */
    }
    CHECK_EQ_INT(deco_mesh_build(&s_w, 3.0f + DECO_REACH + 2.0f, L + 2.0f, 3.0f, v), 0); /* too far */
    n0 = dropped_live(&s_d);
    CHECK_EQ_INT(deco_use(&s_w, &s_hb, true, &s_d, 3, L + 1, 3), 1); /* out it comes */
    CHECK_EQ_INT(deco_frame_item(&s_w, 3, L + 1, 3), BLOCK_AIR);
    CHECK_EQ_INT(dropped_live(&s_d) - n0, 1);
    CHECK_EQ_INT(box_at(&s_w.boxes, 3, L + 1, 3) == NULL, 1); /* its Box let go */
    held(ITEM_IRON_PICKAXE, 40);
    CHECK_EQ_INT(deco_use(&s_w, &s_hb, true, &s_d, 3, L + 1, 3), 1);
    CHECK_EQ_INT(box_at(&s_w.boxes, 3, L + 1, 3)->count[0], 40); /* whole */
    CHECK_EQ_INT(s_hb.block[0] == BLOCK_AIR && s_hb.count[0] == 0, 1);
}

/* Broken, a frame drops its thing too. */
static void broken(void)
{
    GameRules r;
    int n0;

    floor_world();
    memset(&r, 0, sizeof r);
    r.mode = GAMEMODE_SURVIVAL;
    world_set_shape(&s_w, 3, L + 1, 3, BLOCK_ITEM_FRAME, deco_place_state(FACE_POS_X, 0));
    held(BLOCK_DIRT, 2);
    deco_use(&s_w, &s_hb, true, &s_d, 3, L + 1, 3);
    n0 = dropped_live(&s_d);
    CHECK_EQ_INT(use_chest_broke(&s_d, &s_w.boxes, &r, 3, L + 1, 3, BLOCK_ITEM_FRAME), 1);
    CHECK_EQ_INT(dropped_live(&s_d) - n0, 1);
    CHECK_EQ_INT(box_at(&s_w.boxes, 3, L + 1, 3) == NULL, 1);
    CHECK_EQ_INT(piston_movable(BLOCK_BANNER, 0) || piston_movable(BLOCK_ITEM_FRAME, 0), 0); /* a piston leaves them */
}

/* A dyed banner and a framed thing saved and loaded, in the formats of
 * before (no new version). */
static void saved(void)
{
    static uint8_t boxes[64 * 1024];
    Boxes back;
    size_t n;

    test_world_cleared(&s_w);
    world_set_store(&s_w, &k_store);
    s_len = 0;
    world_set(&s_w, 0, L, 0, BLOCK_STONE);
    world_set_shape(&s_w, 1, L + 1, 1, BLOCK_BANNER, deco_place_state(FACE_POS_Z, 0) | (5 << DECO_DYE_SHIFT));
    world_set_shape(&s_w, 2, L + 1, 1, BLOCK_ITEM_FRAME, deco_place_state(FACE_POS_Z, 0));
    held(ITEM_APPLE, 1);
    deco_use(&s_w, &s_hb, false, &s_d, 2, L + 1, 1);
    n = save_boxes_pack(&s_w.boxes, boxes);
    CHECK_EQ_INT(n <= sizeof boxes, 1);
    world_unload(&s_w, 0, 0);
    world_release(&s_w);
    world_init(&s_w, 0u);
    world_set_store(&s_w, &k_store);
    world_load(&s_w, 0, 0);
    CHECK_EQ_INT(world_get(&s_w, 1, L + 1, 1), BLOCK_BANNER);
    CHECK_EQ_INT(deco_dye_of(world_shape_state(&s_w, 1, L + 1, 1)), 5);
    CHECK_EQ_INT(shape_front(world_shape_state(&s_w, 2, L + 1, 1)), FACE_POS_Z);
    CHECK_EQ_INT(save_boxes_unpack(boxes, (long)n, &back), 1);
    CHECK_EQ_INT(box_at(&back, 2, L + 1, 1) != NULL && box_at(&back, 2, L + 1, 1)->block[0] == ITEM_APPLE, 1);
    world_release(&s_w);
    world_init(&s_w, 0u);
}

static void tiles(void)
{
    CHECK_EQ_INT(block_face_tile(BLOCK_BANNER, FACE_POS_X), TILE_BANNER);
    CHECK_EQ_INT(block_face_tile(BLOCK_ITEM_FRAME, FACE_NEG_Z), TILE_ITEM_FRAME);
    CHECK_EQ_INT(deco_icon_tile(ITEM_APPLE), item_tile(ITEM_APPLE));
    CHECK_EQ_INT(deco_icon_tile(BLOCK_DIRT), block_face_tile(BLOCK_DIRT, FACE_POS_Z));
    /* Their own times and tools (their shape's base is themselves) */
    CHECK_NEAR(mine_time(BLOCK_BANNER), 1.5f, 0.001f);
    CHECK_NEAR(mine_time(BLOCK_ITEM_FRAME), 0.75f, 0.001f);
    CHECK_EQ_INT(tool_wants(BLOCK_BANNER) == TOOL_AXE && tool_wants(BLOCK_ITEM_FRAME) == TOOL_NONE, 1);
    CHECK_EQ_INT(tool_needed(BLOCK_BANNER) || tool_needed(BLOCK_ITEM_FRAME), 0);
}

void test_deco(void)
{
    crafted();
    hung();
    dyed();
    framed();
    broken();
    saved();
    tiles();
}
