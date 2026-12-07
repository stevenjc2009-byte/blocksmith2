/* BLK-20: vines. One id, no state: a vine hangs on the side of any solid
 * block beside its cell, is drawn as a panel on each such side, is climbed
 * like a ladder, and goes when the block it hung on is broken. */
#include <stdint.h>

#include "block.h"
#include "chunk.h"
#include "chunk_mesh.h"
#include "item.h"
#include "mesh.h"
#include "mine.h"
#include "more_blk.h"
#include "place.h"
#include "player.h"
#include "sfx.h"
#include "test.h"
#include "test_v040.h"
#include "vine.h"
#include "world.h"

#define L 40

static int put(World *w, int x, int y, int z, int face)
{
    Player far = { 60.5f, 60.0f, 60.5f, 0.0f, true };
    RayHit h = { x, y, z, face, 1.0f };
    int px, py, pz;

    return place_block(w, &far, &h, BLOCK_VINE, &px, &py, &pz);
}

static void check_rules(void)
{
    CHECK_EQ_INT(BLOCK_VINE, BLOCK_LILY_PAD + 1);
    CHECK_EQ_INT(BLOCK_VINE, BLOCK_CARROTS - 1); /* PLAY-7's crops after it */
    CHECK_EQ_INT(block_is_plant(BLOCK_VINE), 0);
    CHECK_EQ_INT(block_solid(BLOCK_VINE) || block_opaque(BLOCK_VINE), 0);
    CHECK_NEAR(mine_time(BLOCK_VINE), 0.3, 1e-6);
    CHECK_EQ_INT(item_drop_of(BLOCK_VINE), BLOCK_VINE);
    CHECK_EQ_INT(mor_sfx(BLOCK_VINE), SFX_SOFT);
    CHECK_EQ_INT(mb_in_picker(BLOCK_VINE), 1);
    CHECK_EQ_INT(block_id_ok(BLOCK_VINE), 1);
}

static void check_walls(void)
{
    static World w;

    test_world_cleared(&w);
    CHECK_EQ_INT(vine_walls(&w, 4, L, 4), 0);
    world_set(&w, 5, L, 4, BLOCK_STONE);
    CHECK_EQ_INT(vine_walls(&w, 4, L, 4), 1 << FACE_POS_X);
    world_set(&w, 4, L, 3, BLOCK_LOG);
    CHECK_EQ_INT(vine_walls(&w, 4, L, 4), (1 << FACE_POS_X) | (1 << FACE_NEG_Z));
    world_set(&w, 3, L, 4, BLOCK_SHORT_GRASS); /* a plant is no wall */
    world_set(&w, 4, L, 5, BLOCK_VINE);        /* nor is a vine */
    world_set(&w, 4, L - 1, 4, BLOCK_STONE);   /* nor what is under or over it */
    world_set(&w, 4, L + 1, 4, BLOCK_STONE);
    CHECK_EQ_INT(vine_walls(&w, 4, L, 4), (1 << FACE_POS_X) | (1 << FACE_NEG_Z));
    CHECK_EQ_INT(vine_walled(&w, 40, L, 40), 0);
}

static void check_place(void)
{
    static World w;

    test_world_cleared(&w);
    world_set(&w, 5, L, 4, BLOCK_STONE);
    world_set(&w, 12, L, 4, BLOCK_STONE);
    world_set(&w, 20, L, 4, BLOCK_STONE);
    /* aimed at the stone's west side: into the cell beside it */
    CHECK_EQ_INT(put(&w, 5, L, 4, FACE_NEG_X), 1);
    CHECK_EQ_INT(world_get(&w, 4, L, 4), BLOCK_VINE);
    /* aimed at its top: the cell over it has no wall beside it */
    CHECK_EQ_INT(put(&w, 12, L, 4, FACE_POS_Y), 0);
    CHECK_EQ_INT(world_get(&w, 12, L + 1, 4), BLOCK_AIR);
    /* a vine goes where a plant stood, against a wall */
    world_set(&w, 19, L, 4, BLOCK_POPPY);
    CHECK_EQ_INT(put(&w, 20, L, 4, FACE_NEG_X), 1);
    CHECK_EQ_INT(world_get(&w, 19, L, 4), BLOCK_VINE);
    /* not into a solid cell */
    CHECK_EQ_INT(put(&w, 5, L, 4, FACE_POS_X), 1); /* its east side is free, and against it */
    world_set(&w, 5, L, 5, BLOCK_STONE);
    CHECK_EQ_INT(put(&w, 5, L, 4, FACE_POS_Z), 0); /* that is stone now */
}

static void check_settle(void)
{
    static World w;
    int f;

    test_world_cleared(&w);
    world_set(&w, 5, L, 4, BLOCK_STONE);
    world_set(&w, 4, L, 4, BLOCK_VINE);    /* on the stone's west side only */
    world_set(&w, 4, L, 3, BLOCK_LOG);     /* ... and a log to its north */
    world_set(&w, 5, L, 6, BLOCK_STONE);
    world_set(&w, 5, L, 7, BLOCK_VINE);    /* a vine on the second stone's north... */
    world_set(&w, 6, L, 5, BLOCK_STONE);
    world_set(&w, 6, L, 6, BLOCK_VINE);    /* ... and one against stone (6, L, 5) and (5, L, 6) */
    CHECK_EQ_INT(world_break(&w, 5, L, 4), 1); /* one wall of two gone: it stays */
    CHECK_EQ_INT(world_get(&w, 4, L, 4), BLOCK_VINE);
    CHECK_EQ_INT(world_break(&w, 4, L, 3), 1); /* the last wall: it goes */
    CHECK_EQ_INT(world_get(&w, 4, L, 4), BLOCK_AIR);
    CHECK_EQ_INT(world_break(&w, 5, L, 6), 1); /* (5, L, 7) had only that stone; (6, L, 6) has (6, L, 5) too */
    CHECK_EQ_INT(world_get(&w, 5, L, 7), BLOCK_AIR);
    CHECK_EQ_INT(world_get(&w, 6, L, 6), BLOCK_VINE);
    /* a vine on each of the four sides of a block goes when it does */
    for (f = 0; f < 4; f++) {
        static const int k_sides[4] = { FACE_POS_X, FACE_NEG_X, FACE_POS_Z, FACE_NEG_Z };
        int vx = 20 + block_face_dx(k_sides[f]), vz = 20 + block_face_dz(k_sides[f]);

        world_set(&w, 20, L, 20, BLOCK_STONE);
        world_set(&w, vx, L, vz, BLOCK_VINE);
        CHECK_EQ_INT(world_break(&w, 20, L, 20), 1);
        CHECK_EQ_INT(world_get(&w, vx, L, vz), BLOCK_AIR);
    }
}

static void check_climb(void)
{
    static World w;
    Player in = { 4.5f, (float)L, 4.5f, 0.0f, false };
    Player out = { 9.5f, (float)L, 9.5f, 0.0f, false };

    test_world_cleared(&w);
    world_set(&w, 4, L, 4, BLOCK_VINE);
    CHECK_EQ_INT(player_on_ladder(&w, &in), 1);
    CHECK_EQ_INT(player_on_ladder(&w, &out), 0);
    CHECK_EQ_INT(player_solid(&w, 4, L, 4), 0); /* walked into, not around */
}

/* A panel (two faces) off each wall, counted and built alike, in a chunk. */
static void check_mesh(void)
{
    static Chunk c;
    static MeshVertex v[600 * MESH_FACE_VERTS], held[MESH_VINE_VERTS];
    static const Chunk *const k_none[NB_COUNT] = { NULL };
    int x, z, base, i, ok = 1;

    CHECK_EQ_INT(mesh_vine(held, 2.0f, 5.0f, 3.0f, 0, 0.0f), 0);
    CHECK_EQ_INT(mesh_vine(held, 2.0f, 5.0f, 3.0f, (1 << FACE_POS_X) | (1 << FACE_NEG_Z), 0.0f),
                 2 * MESH_LADDER_VERTS);
    CHECK_EQ_INT(mesh_block(held, 2.0f, 5.0f, 3.0f, BLOCK_VINE), MESH_LADDER_VERTS);
    /* a wall to the east: the panel hangs a sixteenth off it, at x 2.9375 */
    CHECK_EQ_INT(mesh_vine(held, 2.0f, 5.0f, 3.0f, 1 << FACE_POS_X, 0.0f), MESH_LADDER_VERTS);
    for (i = 0; i < MESH_LADDER_VERTS; i++)
        ok &= held[i].x > 2.9374f && held[i].x < 2.9376f && held[i].y >= 5.0f && held[i].y <= 6.0f;
    CHECK_EQ_INT(ok, 1);
    /* a wall to the north (z - 1): a sixteenth in from the cell's edge, at z 3.0625 */
    CHECK_EQ_INT(mesh_vine(held, 2.0f, 5.0f, 3.0f, 1 << FACE_NEG_Z, 0.0f), MESH_LADDER_VERTS);
    for (ok = 1, i = 0; i < MESH_LADDER_VERTS; i++)
        ok &= held[i].z > 3.0624f && held[i].z < 3.0626f;
    CHECK_EQ_INT(ok, 1);
    chunk_clear(&c);
    for (z = 0; z < CHUNK_SIZE; z++)
        for (x = 0; x < CHUNK_SIZE; x++)
            chunk_set(&c, x, 0, z, BLOCK_STONE);
    chunk_set(&c, 6, 1, 7, BLOCK_STONE);
    base = chunk_mesh_count(&c, k_none);
    chunk_set(&c, 5, 1, 7, BLOCK_VINE); /* one wall */
    CHECK_EQ_INT(chunk_mesh_count(&c, k_none), base + MESH_LADDER_FACES);
    CHECK_EQ_INT(chunk_mesh_build(&c, k_none, 0.0f, 0.0f, v, 600 * MESH_FACE_VERTS),
                 (base + MESH_LADDER_FACES) * MESH_FACE_VERTS);
    chunk_set(&c, 4, 1, 7, BLOCK_STONE); /* a second */
    base = chunk_mesh_count(&c, k_none);
    chunk_set(&c, 5, 1, 7, BLOCK_AIR);
    CHECK_EQ_INT(base - chunk_mesh_count(&c, k_none), 2 * MESH_LADDER_FACES);
    chunk_set(&c, 5, 1, 7, BLOCK_VINE);
    CHECK_EQ_INT(chunk_mesh_build(&c, k_none, 0.0f, 0.0f, v, 600 * MESH_FACE_VERTS),
                 base * MESH_FACE_VERTS);
}

void test_more_vines(void)
{
    check_rules();
    check_walls();
    check_place();
    check_settle();
    check_climb();
    check_mesh();
}
