/* The v0.4.0 plants (BLK-18 on): four more flowers, each a crossed quad you
 * walk through, that breaks at once and drops itself, takes the ground a
 * flower takes (grass, dirt, podzol, coarse dirt; never stone or mud), and
 * makes a dye. */
#include <stdint.h>

#include "block.h"
#include "blocktex.h"
#include "item.h"
#include "dye.h"
#include "mapcolor.h"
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

void test_more_plants(void)
{
    check_flower(BLOCK_TULIP, D_ORANGE);
    check_flower(BLOCK_ALLIUM, D_MAGENTA);
    check_flower(BLOCK_CORNFLOWER, D_BLUE);
    check_flower(BLOCK_SUNFLOWER, D_YELLOW);
    CHECK_EQ_INT(BLOCK_TULIP, BLOCK_GLOW_CRYSTAL + 1);
    CHECK_EQ_INT(BLOCK_SUNFLOWER, BLOCK_TULIP + 3);
}
