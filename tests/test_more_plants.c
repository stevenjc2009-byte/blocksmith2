/* The v0.4.0 plants (BLK-18 on): four more flowers, each a crossed quad you
 * walk through, that breaks at once and drops itself, takes the ground a
 * flower takes (grass, dirt, podzol, coarse dirt; never stone or mud), and
 * makes a dye. */
#include <stdint.h>
#include <string.h>

#include "biome.h"
#include "block.h"
#include "blocktex.h"
#include "chunk.h"
#include "chunk_mesh.h"
#include "farm.h"
#include "item.h"
#include "dye.h"
#include "mapcolor.h"
#include "mesh.h"
#include "mine.h"
#include "more_blk.h"
#include "place.h"
#include "player.h"
#include "recipe.h"
#include "sfx.h"
#include "test.h"
#include "test_v040.h"
#include "world.h"

#define D(c) (ITEM_DYE_WHITE + (BLOCK_WOOL_##c - BLOCK_WOOL_WHITE))
#define D_ORANGE D(ORANGE)
#define D_MAGENTA D(MAGENTA)
#define D_BLUE D(BLUE)
#define D_YELLOW D(YELLOW)

static int put(World *w, const Player *p, int x, int y, int z, int b)
{
    RayHit h = { x, y, z, FACE_POS_Y, 1.0f };
    int px, py, pz;

    return place_block(w, p, &h, b, &px, &py, &pz);
}

/* One flower: what it is, what it makes, where it stands. */
static void check_flower(int b, int dye)
{
    static World w;
    Player far = { 30.5f, 40.0f, 30.5f, 0.0f, true };
    int rgb[3], n, ok = 1;
    int one[1] = { b };

    CHECK_EQ_INT(block_is_plant(b), 1);
    CHECK_EQ_INT(block_solid(b), 0);
    CHECK_EQ_INT(block_opaque(b), 0);
    CHECK_NEAR(mine_time(b), 0.0, 1e-6);
    CHECK_EQ_INT(mor_sfx(b), SFX_SOFT);
    CHECK_EQ_INT(item_drop_of(b), b);
    CHECK_EQ_INT(mb_in_picker(b), 1);
    CHECK_EQ_INT(block_id_ok(b), 1);
    CHECK_EQ_INT(block_face_tile(b, 0) >= TILE_TULIP, 1);
    map_block_rgb(b, rgb);
    CHECK_EQ_INT(rgb[0] != 95 || rgb[1] != 160, 1); /* not the grass green: its own colour */
    CHECK_EQ_INT(mb_made(1, 1, one, &n), dye);
    CHECK_EQ_INT(n, 1);
    test_world_cleared(&w);
    world_set(&w, 4, 39, 4, BLOCK_GRASS);
    world_set(&w, 6, 39, 4, BLOCK_DIRT);
    world_set(&w, 8, 39, 4, BLOCK_PODZOL);
    world_set(&w, 10, 39, 4, BLOCK_COARSE_DIRT);
    world_set(&w, 12, 39, 4, BLOCK_STONE);
    world_set(&w, 14, 39, 4, BLOCK_MUD);
    for (n = 4; n <= 10; n += 2)
        ok &= put(&w, &far, n, 39, 4, b) == 1 && world_get(&w, n, 40, 4) == b && !player_solid(&w, n, 40, 4);
    CHECK_EQ_INT(ok, 1);
    CHECK_EQ_INT(put(&w, &far, 12, 39, 4, b), 0);
    CHECK_EQ_INT(put(&w, &far, 14, 39, 4, b), 0);
    CHECK_EQ_INT(world_get(&w, 12, 40, 4) + world_get(&w, 14, 40, 4), BLOCK_AIR);
}

/* BLK-19: the tall grass and the large fern: plants that drop nothing of
 * themselves, sometimes a seed, and take the biome's grass colour. */
static MeshVertex s_v[600 * MESH_FACE_VERTS], s_ref[MESH_PLANT_VERTS];

static int plant_vertex_r(int b, int biome, MeshVertex *ref_out)
{
    static Chunk c;
    static const Chunk *const k_none[NB_COUNT] = { NULL };
    int x, z, n;

    chunk_clear(&c);
    for (z = 0; z < CHUNK_SIZE; z++)
        for (x = 0; x < CHUNK_SIZE; x++) {
            chunk_set(&c, x, 0, z, BLOCK_STONE);
            c.biome[z][x] = (uint8_t)biome;
        }
    chunk_set(&c, 5, 1, 7, b);
    n = chunk_mesh_build(&c, k_none, 0.0f, 0.0f, s_v, 600 * MESH_FACE_VERTS);
    test_ref_plant(ref_out, 5, 1, 7, b, biome);
    return n >= MESH_PLANT_VERTS && memcmp(s_v + n - MESH_PLANT_VERTS, ref_out, sizeof(MeshVertex) * MESH_PLANT_VERTS) == 0;
}

static void check_tall(int b)
{
    static MeshVertex plains[MESH_PLANT_VERTS];
    int x, z, seeds = 0, ok = 1;

    CHECK_EQ_INT(block_is_plant(b), 1);
    CHECK_EQ_INT(block_solid(b) || block_opaque(b), 0);
    CHECK_NEAR(mine_time(b), 0.0, 1e-6);
    CHECK_EQ_INT(mor_sfx(b), SFX_SOFT);
    CHECK_EQ_INT(item_drop_of(b), BLOCK_AIR);
    CHECK_EQ_INT(mb_in_picker(b), 1);
    CHECK_EQ_INT(block_id_ok(b), 1);
    for (z = 0; z < 64; z++)
        for (x = 0; x < 64; x++)
            seeds += farm_seeds(2026u, x, 40, z, b);
    CHECK_EQ_INT(seeds > 4096 / (FARM_GRASS_SEEDS / 2) * 8 / 10 && seeds < 4096 / (FARM_GRASS_SEEDS / 2) * 12 / 10, 1);
    /* Tinted as the grass is: drawn the same as the reference tint, and different in two biomes. */
    ok &= plant_vertex_r(b, BIOME_PLAINS, plains) && plant_vertex_r(b, BIOME_SWAMP, s_ref);
    CHECK_EQ_INT(ok, 1);
    CHECK_EQ_INT(plains[0].r != s_ref[0].r || plains[0].g != s_ref[0].g, 1);
}

void test_more_plants(void)
{
    check_flower(BLOCK_TULIP, D_ORANGE);
    check_flower(BLOCK_ALLIUM, D_MAGENTA);
    check_flower(BLOCK_CORNFLOWER, D_BLUE);
    check_flower(BLOCK_SUNFLOWER, D_YELLOW);
    check_tall(BLOCK_TALL_GRASS);
    check_tall(BLOCK_LARGE_FERN);
    CHECK_EQ_INT(BLOCK_TALL_GRASS, BLOCK_SUNFLOWER + 1);
    CHECK_EQ_INT(BLOCK_LARGE_FERN, BLOCK_TALL_GRASS + 1);
    CHECK_EQ_INT(BLOCK_TULIP, BLOCK_GLOW_CRYSTAL + 1);
    CHECK_EQ_INT(BLOCK_SUNFLOWER, BLOCK_TULIP + 3);
    CHECK_EQ_INT(block_face_tile(BLOCK_TULIP, 0), TILE_TULIP); /* each draws its own tile */
    CHECK_EQ_INT(block_face_tile(BLOCK_ALLIUM, 0), TILE_ALLIUM);
    CHECK_EQ_INT(block_face_tile(BLOCK_CORNFLOWER, 0), TILE_CORNFLOWER);
    CHECK_EQ_INT(block_face_tile(BLOCK_SUNFLOWER, 0), TILE_SUNFLOWER);
    CHECK_EQ_INT(block_face_tile(BLOCK_TALL_GRASS, 0), TILE_TALL_GRASS);
    CHECK_EQ_INT(block_face_tile(BLOCK_LARGE_FERN, 0), TILE_LARGE_FERN);
}
