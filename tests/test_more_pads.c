/* BLK-21: the lily pad. A flat leaf that goes on the top of still water,
 * is a sixteenth thick, can be stood on, breaks at once and drops itself,
 * and goes when the bucket takes the water under it. */
#include <stdint.h>
#include <string.h>

#include "bag.h"
#include "block.h"
#include "body.h"
#include "bucket.h"
#include "chunk.h"
#include "chunk_mesh.h"
#include "dropped.h"
#include "gamemode.h"
#include "hotbar.h"
#include "item.h"
#include "mesh.h"
#include "mine.h"
#include "more_blk.h"
#include "place.h"
#include "player.h"
#include "sfx.h"
#include "test.h"
#include "test_v040.h"
#include "world.h"

#define F 39 /* the floor; water on it from F + 1 */

static int put(World *w, int x, int y, int z, int face)
{
    Player far = { 30.5f, 60.0f, 30.5f, 0.0f, true };
    RayHit h = { x, y, z, face, 1.0f };
    int px, py, pz;

    return place_block(w, &far, &h, BLOCK_LILY_PAD, &px, &py, &pz);
}

static void check_rules(void)
{
    CHECK_EQ_INT(BLOCK_LILY_PAD, BLOCK_LARGE_FERN + 1);
    CHECK_EQ_INT(block_is_plant(BLOCK_LILY_PAD), 0); /* its own flat shape */
    CHECK_EQ_INT(block_solid(BLOCK_LILY_PAD) || block_opaque(BLOCK_LILY_PAD), 0);
    CHECK_NEAR(mine_time(BLOCK_LILY_PAD), 0.0, 1e-6);
    CHECK_EQ_INT(item_drop_of(BLOCK_LILY_PAD), BLOCK_LILY_PAD);
    CHECK_EQ_INT(mor_sfx(BLOCK_LILY_PAD), SFX_SOFT);
    CHECK_EQ_INT(mb_in_picker(BLOCK_LILY_PAD), 1);
    CHECK_EQ_INT(block_id_ok(BLOCK_LILY_PAD), 1);
}

static void check_place(void)
{
    static World w;
    int x, z;

    test_world_cleared(&w);
    for (z = 0; z < 24; z++)
        for (x = 0; x < 24; x++)
            world_set(&w, x, F, z, BLOCK_STONE);
    world_set(&w, 4, F + 1, 4, BLOCK_WATER);
    world_set(&w, 8, F + 1, 4, BLOCK_WATER);
    world_set(&w, 8, F + 2, 4, BLOCK_WATER);
    world_set(&w, 12, F + 1, 4, BLOCK_WATER);
    world_set(&w, 12, F + 2, 4, BLOCK_STONE); /* covered */
    world_set(&w, 16, F + 1, 4, BLOCK_FLOW_1);
    /* aimed at the lake bed, one deep: on the water's top */
    CHECK_EQ_INT(put(&w, 4, F, 4, FACE_POS_Y), 1);
    CHECK_EQ_INT(world_get(&w, 4, F + 2, 4), BLOCK_LILY_PAD);
    CHECK_EQ_INT(world_get(&w, 4, F + 1, 4), BLOCK_WATER); /* the water stays */
    /* aimed at the water itself, two deep: over the top water */
    CHECK_EQ_INT(put(&w, 8, F + 1, 4, FACE_POS_Y), 1);
    CHECK_EQ_INT(world_get(&w, 8, F + 3, 4), BLOCK_LILY_PAD);
    /* not under a block, not on flowing water, not on dry ground */
    CHECK_EQ_INT(put(&w, 12, F, 4, FACE_POS_Y), 0);
    CHECK_EQ_INT(put(&w, 16, F, 4, FACE_POS_Y), 0);
    CHECK_EQ_INT(put(&w, 20, F, 4, FACE_POS_Y), 0);
    CHECK_EQ_INT(world_get(&w, 12, F + 2, 4) == BLOCK_STONE && world_get(&w, 20, F + 1, 4) == BLOCK_AIR, 1);
    CHECK_EQ_INT(world_get(&w, 16, F + 2, 4), BLOCK_AIR);
}

static void check_stand(void)
{
    static World w;
    ShapeBox b[SHAPE_BOXES_MAX];
    float lo[3] = { 4.3f, 41.0f, 4.3f }, hi[3] = { 4.7f, 42.8f, 4.7f }, edge = 0.0f;

    test_world_cleared(&w);
    world_set(&w, 4, F + 1, 4, BLOCK_WATER);
    world_set(&w, 4, F + 2, 4, BLOCK_LILY_PAD);
    CHECK_EQ_INT(body_cell_boxes(&w, 4, F + 2, 4, b), 1);
    CHECK_NEAR(b[0].hi[1] - b[0].lo[1], 1.0 / 16.0, 1e-6);
    CHECK_NEAR(b[0].lo[1], (double)(F + 2), 1e-6);
    CHECK_EQ_INT(player_solid(&w, 4, F + 2, 4), 0); /* only its leaf is in the way, not the cell */
    /* a body whose feet are in the leaf stands on it; one above it is clear */
    CHECK_EQ_INT(body_box_hits(&w, lo, hi, 1, -1, &edge), 1);
    CHECK_NEAR(edge, (double)(F + 2) + 1.0 / 16.0, 1e-6);
    lo[1] = (float)(F + 2) + 0.07f;
    hi[1] = lo[1] + 1.8f;
    CHECK_EQ_INT(body_box_hits(&w, lo, hi, 1, -1, &edge), 0);
}

/* The bucket takes the water, the pad on it goes too. */
static void check_bucket(void)
{
    static World w;
    static Hotbar hb;
    static Bag bag;
    static Dropped d;
    static const GameRules k_creative = { GAMEMODE_CREATIVE, DEATH_NORMAL };
    Player p = { 30.5f, 60.0f, 30.5f, 0.0f, true };
    RayHit h = { 4, F + 1, 4, FACE_POS_Y, 1.0f };
    int at[3] = { 0, 0, 0 };

    test_world_cleared(&w);
    memset(&hb, 0, sizeof hb);
    memset(&bag, 0, sizeof bag);
    dropped_init(&d);
    hb.block[0] = ITEM_BUCKET;
    hb.count[0] = 1;
    world_set(&w, 4, F + 1, 4, BLOCK_WATER);
    world_set(&w, 4, F + 2, 4, BLOCK_LILY_PAD);
    CHECK_EQ_INT(bucket_use(&w, &hb, &bag, &d, &k_creative, &p, &h, at), BUCKET_TOOK);
    CHECK_EQ_INT(world_get(&w, 4, F + 1, 4), BLOCK_AIR);
    CHECK_EQ_INT(world_get(&w, 4, F + 2, 4), BLOCK_AIR);
}

/* A flat quad pair, level a sixteenth up, both sides (the rail's mesh). */
static void check_mesh(void)
{
    static MeshVertex v[MESH_RAIL_VERTS];
    int i, ok = 1;

    CHECK_EQ_INT(mesh_block(v, 2.0f, 5.0f, 3.0f, BLOCK_LILY_PAD), MESH_RAIL_VERTS);
    for (i = 0; i < MESH_RAIL_VERTS; i++)
        ok &= v[i].y > 5.06f && v[i].y < 5.07f && v[i].x >= 2.0f && v[i].x <= 3.0f && v[i].z >= 3.0f && v[i].z <= 4.0f;
    CHECK_EQ_INT(ok, 1);
}

/* In a chunk: exactly the flat pair of faces, counted and built alike. */
static void check_chunk_mesh(void)
{
    static Chunk c;
    static MeshVertex v[600 * MESH_FACE_VERTS];
    static const Chunk *const k_none[NB_COUNT] = { NULL };
    int x, z, floor_faces;

    chunk_clear(&c);
    for (z = 0; z < CHUNK_SIZE; z++)
        for (x = 0; x < CHUNK_SIZE; x++)
            chunk_set(&c, x, 0, z, BLOCK_STONE);
    floor_faces = chunk_mesh_count(&c, k_none);
    chunk_set(&c, 5, 1, 7, BLOCK_LILY_PAD);
    CHECK_EQ_INT(chunk_mesh_count(&c, k_none), floor_faces + MESH_RAIL_FACES);
    CHECK_EQ_INT(chunk_mesh_build(&c, k_none, 0.0f, 0.0f, v, 600 * MESH_FACE_VERTS),
                 (floor_faces + MESH_RAIL_FACES) * MESH_FACE_VERTS);
}

void test_more_pads(void)
{
    check_rules();
    check_place();
    check_stand();
    check_bucket();
    check_mesh();
    check_chunk_mesh();
}
