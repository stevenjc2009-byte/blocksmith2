#include "test.h"

#include "block.h"
#include "blocktex.h"
#include "circ.h"
#include "circuit.h"
#include "mesh.h"
#include "item.h"
#include "piston.h"
#include "recipe.h"
#include "save.h"
#include "shape.h"
#include "shape_world.h"
#include "tool.h"
#include "test_build2.h"

/* BUILD-5: pistons and sticky pistons (piston.h): the push, its limit and
 * what stops it, the pull, the head going with its piston, the tiles, the
 * circuits driving them, and a pushed-out piston saved and loaded. */

#define L 10 /* the stone floor's top; the pistons stand at L + 1 */

static World s_w;
static Circuits s_c;
static int32_t s_moved[PISTON_MOVED_MAX][3];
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

static void floor_world(void)
{
    int x, z;

    test_world_cleared(&s_w);
    for (z = -20; z < 20; z++)
        for (x = -20; x < 20; x++)
            world_set(&s_w, x, L, z, BLOCK_STONE);
    circuit_attach(&s_c, &s_w);
}

static int at(int x, int z)
{
    return world_get(&s_w, x, L + 1, z);
}

static int st(int x, int z)
{
    return world_shape_state(&s_w, x, L + 1, z);
}

static void put(int x, int z, int b, int s)
{
    world_set_shape(&s_w, x, L + 1, z, b, s);
}

static int update(bool powered)
{
    return piston_update(&s_w, 0, L + 1, 0, powered, s_moved);
}

/* A piston at the origin facing +x, n cobblestones in front of it. */
static void row(int piston, int n)
{
    int x;

    floor_world();
    put(0, 0, piston, FACE_POS_X);
    for (x = 1; x <= n; x++)
        put(x, 0, BLOCK_COBBLESTONE, 0);
}

static void placing(void)
{
    CHECK_EQ_INT(piston_place_state(0.0f, 0.0f), FACE_POS_Z); /* looking north: its front at the player */
    CHECK_EQ_INT(piston_place_state(1.5707963f, 0.0f), FACE_NEG_X);
    CHECK_EQ_INT(piston_place_state(3.1415927f, 0.3f), FACE_NEG_Z);
    CHECK_EQ_INT(piston_place_state(4.712389f, -0.3f), FACE_POS_X);
    CHECK_EQ_INT(piston_place_state(1.0f, -1.2f), FACE_POS_Y); /* looking down: front up */
    CHECK_EQ_INT(piston_place_state(1.0f, 1.2f), FACE_NEG_Y);
}

static void pushes(void)
{
    int x;

    row(BLOCK_PISTON, PISTON_PUSH_MAX);
    put(1, 0, BLOCK_STONE_SLAB, SHAPE_TOP); /* its state goes with it */
    CHECK_EQ_INT(update(false), 0);
    CHECK_EQ_INT(at(1, 0), BLOCK_STONE_SLAB); /* unpowered: nothing */
    CHECK_EQ_INT(update(true), PISTON_PUSH_MAX + 2);
    CHECK_EQ_INT(at(0, 0), BLOCK_PISTON);
    CHECK_EQ_INT(st(0, 0), FACE_POS_X | PISTON_OUT);
    CHECK_EQ_INT(at(1, 0), BLOCK_PISTON_HEAD);
    CHECK_EQ_INT(st(1, 0), FACE_POS_X);
    CHECK_EQ_INT(at(2, 0), BLOCK_STONE_SLAB);
    CHECK_EQ_INT(st(2, 0), SHAPE_TOP);
    for (x = 3; x <= PISTON_PUSH_MAX + 1; x++)
        CHECK_EQ_INT(at(x, 0), BLOCK_COBBLESTONE);
    CHECK_EQ_INT(at(PISTON_PUSH_MAX + 2, 0), BLOCK_AIR);
    CHECK_EQ_INT(update(true), 0); /* out already */
    CHECK_EQ_INT(update(false), 2); /* back: the base, the head's cell */
    CHECK_EQ_INT(st(0, 0), FACE_POS_X);
    CHECK_EQ_INT(at(1, 0), BLOCK_AIR);
    CHECK_EQ_INT(at(2, 0), BLOCK_STONE_SLAB); /* a plain piston leaves them */
    /* Up: the head over it. */
    floor_world();
    world_set_shape(&s_w, 0, L + 1, 0, BLOCK_STICKY_PISTON, FACE_POS_Y);
    world_set(&s_w, 0, L + 2, 0, BLOCK_DIRT);
    CHECK_EQ_INT(update(true), 3);
    CHECK_EQ_INT(world_get(&s_w, 0, L + 2, 0), BLOCK_STICKY_HEAD);
    CHECK_EQ_INT(world_get(&s_w, 0, L + 3, 0), BLOCK_DIRT);
}

static void blocked(void)
{
    row(BLOCK_PISTON, PISTON_PUSH_MAX + 1); /* one too many */
    CHECK_EQ_INT(update(true), 0);
    CHECK_EQ_INT(st(0, 0), FACE_POS_X);
    CHECK_EQ_INT(at(1, 0), BLOCK_COBBLESTONE);
    CHECK_EQ_INT(at(PISTON_PUSH_MAX + 2, 0), BLOCK_AIR);
    row(BLOCK_PISTON, 3);
    put(2, 0, BLOCK_OBSIDIAN, 0);
    CHECK_EQ_INT(update(true), 0);
    CHECK_EQ_INT(at(1, 0), BLOCK_COBBLESTONE);
    row(BLOCK_PISTON, 1);
    put(2, 0, BLOCK_CHEST, 0); /* what keeps things stays */
    CHECK_EQ_INT(update(true), 0);
    row(BLOCK_PISTON, 1);
    put(2, 0, BLOCK_TORCH, 0); /* a torch in the way stops it */
    CHECK_EQ_INT(update(true), 0);
    CHECK_EQ_INT(at(2, 0), BLOCK_TORCH);
    row(BLOCK_PISTON, 1);
    put(2, 0, BLOCK_DANDELION, 0); /* a plant is crushed */
    CHECK_EQ_INT(update(true) > 0, 1);
    CHECK_EQ_INT(at(2, 0), BLOCK_COBBLESTONE);
    CHECK_EQ_INT(piston_movable(BLOCK_PISTON, FACE_POS_X), 1);
    CHECK_EQ_INT(piston_movable(BLOCK_PISTON, FACE_POS_X | PISTON_OUT), 0);
    CHECK_EQ_INT(piston_movable(BLOCK_PISTON_HEAD, FACE_POS_X), 0);
    CHECK_EQ_INT(piston_movable(BLOCK_SIGN, 0) || piston_movable(BLOCK_AIR, 0), 0);
}

static void pulls(void)
{
    row(BLOCK_STICKY_PISTON, 1);
    put(1, 0, BLOCK_STONE_SLAB, SHAPE_TOP);
    CHECK_EQ_INT(update(true), 3);
    CHECK_EQ_INT(at(1, 0), BLOCK_STICKY_HEAD);
    CHECK_EQ_INT(update(false), 3); /* the base, the head's cell, the pulled one's */
    CHECK_EQ_INT(at(1, 0), BLOCK_STONE_SLAB);
    CHECK_EQ_INT(st(1, 0), SHAPE_TOP);
    CHECK_EQ_INT(at(2, 0), BLOCK_AIR);
    CHECK_EQ_INT(st(0, 0), FACE_POS_X);
    row(BLOCK_STICKY_PISTON, 1);
    update(true);
    put(3, 0, BLOCK_OBSIDIAN, 0);
    world_set(&s_w, 2, L + 1, 0, BLOCK_AIR);
    put(2, 0, BLOCK_OBSIDIAN, 0); /* not pulled: the head goes alone */
    CHECK_EQ_INT(update(false), 2);
    CHECK_EQ_INT(at(1, 0), BLOCK_AIR);
    CHECK_EQ_INT(at(2, 0), BLOCK_OBSIDIAN);
}

static void broken(void)
{
    row(BLOCK_PISTON, 0);
    update(true);
    world_break(&s_w, 0, L + 1, 0); /* the piston: its head goes */
    CHECK_EQ_INT(at(1, 0), BLOCK_AIR);
    row(BLOCK_STICKY_PISTON, 0);
    update(true);
    world_break(&s_w, 1, L + 1, 0); /* the head: its piston goes */
    CHECK_EQ_INT(at(0, 0), BLOCK_AIR);
    row(BLOCK_PISTON, 0);
    update(true);
    world_set(&s_w, 1, L + 1, 0, BLOCK_AIR); /* its head gone some other way: drawn in */
    CHECK_EQ_INT(update(true), 1);
    CHECK_EQ_INT(st(0, 0), FACE_POS_X);
    CHECK_EQ_INT(block_unturned(BLOCK_PISTON_HEAD), BLOCK_PISTON); /* drops its piston */
    CHECK_EQ_INT(block_unturned(BLOCK_STICKY_HEAD), BLOCK_STICKY_PISTON);
    CHECK_EQ_INT(block_solid(BLOCK_PISTON) && block_opaque(BLOCK_PISTON), 1);
    CHECK_EQ_INT(block_solid(BLOCK_PISTON_HEAD) && !block_opaque(BLOCK_PISTON_HEAD), 1);
}

static void tiles(void)
{
    CHECK_EQ_INT(piston_tile(BLOCK_PISTON, FACE_NEG_Z, FACE_NEG_Z), TILE_PISTON_FRONT);
    CHECK_EQ_INT(piston_tile(BLOCK_STICKY_PISTON, FACE_NEG_Z, FACE_NEG_Z), TILE_STICKY_FRONT);
    CHECK_EQ_INT(piston_tile(BLOCK_PISTON, FACE_NEG_Z | PISTON_OUT, FACE_NEG_Z), TILE_PISTON_INNER);
    CHECK_EQ_INT(piston_tile(BLOCK_PISTON, FACE_NEG_Z, FACE_POS_Z), TILE_PISTON_BACK);
    CHECK_EQ_INT(piston_tile(BLOCK_PISTON, FACE_NEG_Z, FACE_POS_Y), TILE_PISTON_SIDE);
    CHECK_EQ_INT(piston_tile(BLOCK_STICKY_HEAD, FACE_NEG_Z, FACE_NEG_Z), TILE_STICKY_FRONT);
    CHECK_EQ_INT(piston_tile(BLOCK_PISTON_HEAD, FACE_NEG_Z, FACE_POS_X), TILE_PISTON_ARM);
    CHECK_EQ_INT(block_face_tile(BLOCK_PISTON, FACE_POS_Y), TILE_PISTON_FRONT); /* held: front up */
    CHECK_EQ_INT(block_face_tile(BLOCK_PISTON, FACE_NEG_X), TILE_PISTON_SIDE);
    CHECK_EQ_INT(TILE_BUILD_FIRST >= TILE_CIRC_END && TILE_BUILD_END <= TILE_RIFT, 1);
}

/* The side's top (uv[3], its planks) lies at the front's edge. */
static void spun(void)
{
    MeshVertex v[MESH_FACE_VERTS], d[MESH_FACE_VERTS];
    unsigned char ao[4] = { 0, 0, 0, 0 };
    float lit[4] = { 0, 0, 0, 0 }, uv[4];
    int i, f, bad = 0, same = 0;

    blocktex_tile_uv(TILE_PISTON_SIDE, uv);
    mesh_face_lit(v, 0.0f, 0.0f, 0.0f, FACE_POS_Z, TILE_PISTON_SIDE, ao, lit);
    piston_spin_uv(v, MESH_FACE_VERTS, TILE_PISTON_SIDE, FACE_POS_X, FACE_POS_Z, 0.0f, 0.0f, 0.0f);
    for (i = 0; i < MESH_FACE_VERTS; i++)
        bad += v[i].v != (v[i].x > 0.5f ? uv[3] : uv[1]);
    CHECK_EQ_INT(bad, 0);
    bad = 0;
    mesh_face_lit(v, 0.0f, 0.0f, 0.0f, FACE_POS_Y, TILE_PISTON_SIDE, ao, lit);
    piston_spin_uv(v, MESH_FACE_VERTS, TILE_PISTON_SIDE, FACE_NEG_Z, FACE_POS_Y, 0.0f, 0.0f, 0.0f);
    for (i = 0; i < MESH_FACE_VERTS; i++)
        bad += v[i].v != (v[i].z < 0.5f ? uv[3] : uv[1]);
    CHECK_EQ_INT(bad, 0);
    for (f = 0; f < FACE_COUNT; f++) { /* front up: as a plain block's */
        mesh_face_lit(v, 3.0f, 4.0f, 5.0f, f, TILE_PISTON_SIDE, ao, lit);
        for (i = 0; i < MESH_FACE_VERTS; i++)
            d[i] = v[i];
        piston_spin_uv(v, MESH_FACE_VERTS, TILE_PISTON_SIDE, FACE_POS_Y, f, 3.0f, 4.0f, 5.0f);
        for (i = 0; i < MESH_FACE_VERTS; i++)
            same += v[i].u == d[i].u && v[i].v == d[i].v;
    }
    CHECK_EQ_INT(same, FACE_COUNT * MESH_FACE_VERTS);
}

/* Moved cells noted by the circuits this tick. */
static int noted(int x, int z)
{
    int i, n = 0;

    for (i = 0; i < s_c.changed_n; i++)
        n += s_c.changed[i].x == x && s_c.changed[i].y == L + 1 && s_c.changed[i].z == z && s_c.changed[i].torch && s_c.changed[i].sky &&
             s_c.changed[i].plant;
    return n;
}

static void powered(void)
{
    int i, seen = 0;

    row(BLOCK_STICKY_PISTON, 1);
    put(0, 1, BLOCK_LEVER, 0); /* beside it */
    for (i = 0; i < 4; i++)
        circuit_update(&s_c, &s_w, CIRC_TICK);
    CHECK_EQ_INT(at(1, 0), BLOCK_COBBLESTONE);
    circuit_use(&s_w, 0, L + 1, 1);
    for (i = 0; i < 4; i++) {
        circuit_update(&s_c, &s_w, CIRC_TICK);
        seen += noted(2, 0);
    }
    CHECK_EQ_INT(at(1, 0), BLOCK_STICKY_HEAD);
    CHECK_EQ_INT(at(2, 0), BLOCK_COBBLESTONE);
    CHECK_EQ_INT(seen, 1); /* the meshes told */
    circuit_use(&s_w, 0, L + 1, 1);
    for (i = 0; i < 4; i++)
        circuit_update(&s_c, &s_w, CIRC_TICK);
    CHECK_EQ_INT(at(1, 0), BLOCK_COBBLESTONE); /* pulled back */
    CHECK_EQ_INT(at(2, 0), BLOCK_AIR);
}

/* A pushed-out piston saved and loaded as it was, in the chunk format of
 * before (no new version: the state byte was saved already). */
static void saved(void)
{
    test_world_cleared(&s_w);
    world_set_store(&s_w, &k_store);
    s_len = 0;
    world_set(&s_w, 0, L, 0, BLOCK_STONE);
    world_set_shape(&s_w, 1, L + 1, 1, BLOCK_STICKY_PISTON, FACE_POS_Z);
    piston_update(&s_w, 1, L + 1, 1, true, s_moved);
    world_unload(&s_w, 0, 0);
    CHECK_EQ_INT(s_len > 0, 1);
    world_release(&s_w);
    world_init(&s_w, 0u);
    world_set_store(&s_w, &k_store);
    world_load(&s_w, 0, 0);
    CHECK_EQ_INT(world_get(&s_w, 1, L + 1, 1), BLOCK_STICKY_PISTON);
    CHECK_EQ_INT(world_shape_state(&s_w, 1, L + 1, 1), FACE_POS_Z | PISTON_OUT);
    CHECK_EQ_INT(world_get(&s_w, 1, L + 1, 2), BLOCK_STICKY_HEAD);
    CHECK_EQ_INT(world_shape_state(&s_w, 1, L + 1, 2), FACE_POS_Z);
    CHECK_EQ_INT(piston_update(&s_w, 1, L + 1, 1, false, s_moved), 2); /* and draws back */
    world_release(&s_w);
    world_init(&s_w, 0u);
}

static void crafted(void)
{
    int grid[CRAFT_CELLS] = { BLOCK_PLANKS, BLOCK_PLANKS, BLOCK_PLANKS, BLOCK_COBBLESTONE, ITEM_IRON_INGOT,
                              BLOCK_COBBLESTONE, BLOCK_COBBLESTONE, BLOCK_RED_DUST, BLOCK_COBBLESTONE };
    const Recipe *r = recipe_match(grid);

    CHECK_EQ_INT(r != NULL && r->out == BLOCK_PISTON, 1);
    CHECK_EQ_INT(tool_wants(BLOCK_PISTON) == TOOL_PICKAXE && !tool_needed(BLOCK_STICKY_PISTON), 1); /* quicker, not needed */
}

void test_piston(void)
{
    crafted();
    placing();
    pushes();
    blocked();
    pulls();
    broken();
    tiles();
    spun();
    powered();
    saved();
}
