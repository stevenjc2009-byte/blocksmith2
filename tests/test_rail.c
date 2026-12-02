#include <math.h>

#include "block.h"
#include "blocktex.h"
#include "item.h"
#include "mesh.h"
#include "mine.h"
#include "place.h"
#include "player.h"
#include "rail.h"
#include "recipe.h"
#include "test.h"
#include "tool.h"
#include "world.h"

/* Row 6-06a: rails. Their ids and ends, how a track laid one rail after
 * another joins up (straight, corners, slopes), what breaks them, their
 * mesh and pictures, and the recipes for rails, the minecart and the
 * boat. */

#define L 64 /* the height the rails lie at, on stone at L - 1 */
#define EAST 1.5707963f /* a yaw looking along +x (camera.h: 0 looks along -z) */

static World s_w;
static uint32_t s_atlas[BLOCKTEX_TEXELS];

static int at(int x, int y, int z)
{
    return world_get(&s_w, x, y, z);
}

/* Stone from x, z -8 to 8 up to L - 1, air above. */
static void ground(void)
{
    int x, z;

    test_world_cleared(&s_w);
    for (z = -8; z <= 8; z++)
        for (x = -8; x <= 8; x++)
            world_set(&s_w, x, L - 1, z, BLOCK_STONE);
}

/* Texel (x, y) of a tile, y from the top of the tile. */
static uint32_t texel(int tile, int x, int y)
{
    int tx = (tile % BLOCKTEX_PER_ROW) * BLOCKTEX_TILE;
    int ty = (tile / BLOCKTEX_PER_ROW) * BLOCKTEX_TILE;

    return s_atlas[(ty + y) * BLOCKTEX_SIZE + tx + x];
}

static bool solid_texel(int tile, int x, int y)
{
    return (texel(tile, x, y) & 0xFF) == 0xFF;
}

/* Ten ids after every older block, each two ends; the corners' ends meet
 * at a corner, the slopes' second end is the high one. */
static void test_rail_ids(void)
{
    int s, b, ends[6] = { 0 };

    CHECK_EQ_INT(BLOCK_RAIL, BLOCK_WHEAT_RIPE + 1); /* after every older id: saves keep */
    CHECK_EQ_INT(BLOCK_RAIL_END, BLOCK_RAIL + RAIL_SHAPES - 1);
    CHECK_EQ_INT(BLOCK_SIGN, BLOCK_RAIL_END + 1); /* row 7-10: the signs after them */
    CHECK_EQ_INT(block_is_rail(BLOCK_RAIL - 1), 0);
    CHECK_EQ_INT(block_is_rail(BLOCK_RAIL_END + 1), 0);
    CHECK_EQ_INT(rail_end(BLOCK_STONE, 0), -1);
    CHECK_EQ_INT(rail_end(BLOCK_RAIL, 2), -1);
    CHECK_EQ_INT(rail_rise(BLOCK_STONE), -1);
    for (s = 0; s < RAIL_SHAPES; s++) {
        int e0, e1;

        b = BLOCK_RAIL + s;
        e0 = rail_end(b, 0);
        e1 = rail_end(b, 1);
        CHECK_EQ_INT(block_is_rail(b), 1);
        CHECK_EQ_INT(block_solid(b), 0);
        CHECK_EQ_INT(block_unturned(b), BLOCK_RAIL);
        CHECK_EQ_INT(item_drop_of(b), BLOCK_RAIL);
        CHECK_EQ_INT(e0 != FACE_POS_Y && e0 != FACE_NEG_Y && e1 != FACE_POS_Y && e1 != FACE_NEG_Y, 1);
        CHECK_EQ_INT(e0 != e1, 1);
        CHECK_EQ_INT(rail_has_end(b, e0) && rail_has_end(b, e1), 1);
        CHECK_EQ_INT(rail_has_end(b, FACE_POS_Y), 0);
        if (s >= RAIL_PX_PZ && s <= RAIL_PX_NZ) /* a corner: one end on each axis */
            CHECK_EQ_INT((e0 ^ e1) >= 2, 1);
        else /* straight: both on one axis */
            CHECK_EQ_INT(e0 ^ e1, 1);
        CHECK_EQ_INT(rail_rise(b), s >= RAIL_UP_PX ? e1 : -1);
        ends[e0]++;
        ends[e1]++;
        CHECK_EQ_INT(block_face_tile(b, FACE_POS_Y),
                     s >= RAIL_PX_PZ && s <= RAIL_PX_NZ ? TILE_RAIL_CORNER : TILE_RAIL);
        CHECK_NEAR(mine_time(b), 1.05f, 0.001f);
        CHECK_EQ_INT(tool_wants(b), TOOL_PICKAXE);
        CHECK_EQ_INT(tool_needed(b), 0); /* a hand gets it too */
    }
    CHECK_EQ_INT(ends[FACE_POS_X] == 5 && ends[FACE_NEG_X] == 5 && ends[FACE_POS_Z] == 5 && ends[FACE_NEG_Z] == 5, 1);
    CHECK_EQ_INT(rail_rise(BLOCK_RAIL + RAIL_UP_PX), FACE_POS_X);
    CHECK_EQ_INT(rail_rise(BLOCK_RAIL + RAIL_UP_NZ), FACE_NEG_Z);
}

/* A rail laid alone lies along the way the player looks; one laid next
 * to it turns it to meet; laid on, a line of rails is a straight track. */
static void test_rail_line(void)
{
    int x, nx, ny, nz;

    ground();
    rail_lay(&s_w, 0, L, 0, 0.0f);
    CHECK_EQ_INT(at(0, L, 0), BLOCK_RAIL + RAIL_Z); /* looking along -z */
    rail_lay(&s_w, 3, L, 3, EAST);
    CHECK_EQ_INT(at(3, L, 3), BLOCK_RAIL + RAIL_X);
    rail_lay(&s_w, 3, L, 3, -EAST); /* looking along -x */
    CHECK_EQ_INT(at(3, L, 3), BLOCK_RAIL + RAIL_X);

    rail_lay(&s_w, 1, L, 0, 0.0f); /* beside the first, looking along -z */
    CHECK_EQ_INT(at(1, L, 0), BLOCK_RAIL + RAIL_X);
    CHECK_EQ_INT(at(0, L, 0), BLOCK_RAIL + RAIL_X); /* turned to meet it */
    for (x = 2; x <= 5; x++)
        rail_lay(&s_w, x, L, 0, 0.0f);
    for (x = 0; x <= 5; x++)
        CHECK_EQ_INT(at(x, L, 0), BLOCK_RAIL + RAIL_X);
    CHECK_EQ_INT(rail_links(&s_w, 0, L, 0), 1);
    CHECK_EQ_INT(rail_links(&s_w, 3, L, 0), 2);
    CHECK_EQ_INT(rail_links(&s_w, 5, L, 0), 1);
    CHECK_EQ_INT(rail_link(&s_w, 3, L, 0, FACE_POS_X, &nx, &ny, &nz), 1);
    CHECK_EQ_INT(nx == 4 && ny == L && nz == 0, 1);
    CHECK_EQ_INT(rail_link(&s_w, 3, L, 0, FACE_NEG_X, &nx, &ny, &nz), 1);
    CHECK_EQ_INT(nx == 2 && ny == L && nz == 0, 1);
    CHECK_EQ_INT(rail_link(&s_w, 3, L, 0, FACE_POS_Z, &nx, &ny, &nz), 0); /* no end that way */
    CHECK_EQ_INT(rail_link(&s_w, 5, L, 0, FACE_POS_X, &nx, &ny, &nz), 0); /* the track's end */
    CHECK_EQ_INT(rail_links(&s_w, 3, L, 3), 0); /* the lone one off to the side */

    /* A rail laid beside the track's middle neither turns it nor joins it,
     * nor is turned toward it (it lies along x, as laid). */
    rail_lay(&s_w, 3, L, 1, EAST);
    CHECK_EQ_INT(at(3, L, 1), BLOCK_RAIL + RAIL_X);
    CHECK_EQ_INT(at(3, L, 0), BLOCK_RAIL + RAIL_X);
    CHECK_EQ_INT(rail_links(&s_w, 3, L, 1), 0);
    /* Nor does a second track laid along beside it. */
    for (x = 0; x <= 5; x++)
        rail_lay(&s_w, x, L, -1, EAST);
    for (x = 1; x <= 4; x++) {
        CHECK_EQ_INT(at(x, L, 0), BLOCK_RAIL + RAIL_X);
        CHECK_EQ_INT(rail_links(&s_w, x, L, 0), 2);
    }
}

/* A rail laid off to the side of a track's end turns that end into a
 * corner, one for each of the four turns. */
static void test_rail_corner(void)
{
    static const struct { int ex, ez, side, shape; } k_turn[4] = {
        { 2, 0, FACE_POS_Z, RAIL_NX_PZ }, /* a track east from x 0 to 2, turning south (+z) */
        { 2, 0, FACE_NEG_Z, RAIL_NX_NZ },
        { 0, 0, FACE_POS_Z, RAIL_PX_PZ }, /* its west end turning */
        { 0, 0, FACE_NEG_Z, RAIL_PX_NZ },
    };
    int k, x, nx, ny, nz;

    for (k = 0; k < 4; k++) {
        int sx = k_turn[k].ex, sz = block_face_dz(k_turn[k].side);

        ground();
        for (x = 0; x <= 2; x++)
            rail_lay(&s_w, x, L, 0, EAST);
        rail_lay(&s_w, sx, L, sz, EAST); /* looking along x: it still runs off along z */
        CHECK_EQ_INT(at(sx, L, sz), BLOCK_RAIL + RAIL_Z);
        CHECK_EQ_INT(at(k_turn[k].ex, L, 0), BLOCK_RAIL + k_turn[k].shape);
        CHECK_EQ_INT(at(1, L, 0), BLOCK_RAIL + RAIL_X);
        CHECK_EQ_INT(rail_link(&s_w, k_turn[k].ex, L, 0, k_turn[k].side, &nx, &ny, &nz), 1);
        CHECK_EQ_INT(nx == sx && ny == L && nz == sz, 1);
        CHECK_EQ_INT(rail_links(&s_w, k_turn[k].ex, L, 0), 2);
        CHECK_EQ_INT(rail_links(&s_w, sx, L, sz), 1);
    }

    /* A corner, then on round it: a track that turns. */
    ground();
    for (x = 0; x <= 2; x++)
        rail_lay(&s_w, x, L, 0, EAST);
    for (k = 1; k <= 3; k++)
        rail_lay(&s_w, 2, L, k, 0.0f);
    CHECK_EQ_INT(at(2, L, 0), BLOCK_RAIL + RAIL_NX_PZ);
    CHECK_EQ_INT(at(2, L, 2), BLOCK_RAIL + RAIL_Z);
    CHECK_EQ_INT(rail_links(&s_w, 2, L, 2), 2);
}

/* A rail laid a block up, by the end of a track, turns that end into a
 * slope up to it; the slope joins both. */
static void test_rail_slope(void)
{
    static const int k_up[4] = { RAIL_UP_PX, RAIL_UP_NX, RAIL_UP_PZ, RAIL_UP_NZ };
    static const int k_dir[4] = { FACE_POS_X, FACE_NEG_X, FACE_POS_Z, FACE_NEG_Z };
    int k, nx, ny, nz;

    for (k = 0; k < 4; k++) {
        int f = k_dir[k], dx = block_face_dx(f), dz = block_face_dz(f);
        float yaw = f == FACE_POS_X ? EAST : f == FACE_NEG_X ? -EAST : f == FACE_POS_Z ? 3.1415927f : 0.0f;

        ground();
        world_set(&s_w, 2 * dx, L, 2 * dz, BLOCK_STONE); /* a step up, two along */
        rail_lay(&s_w, -dx, L, -dz, yaw);
        rail_lay(&s_w, 0, L, 0, yaw);
        rail_lay(&s_w, dx, L, dz, yaw);
        rail_lay(&s_w, 2 * dx, L + 1, 2 * dz, yaw); /* on the step */
        CHECK_EQ_INT(at(dx, L, dz), BLOCK_RAIL + k_up[k]);
        CHECK_EQ_INT(at(0, L, 0), BLOCK_RAIL + (dx != 0 ? RAIL_X : RAIL_Z));
        CHECK_EQ_INT(at(2 * dx, L + 1, 2 * dz), BLOCK_RAIL + (dx != 0 ? RAIL_X : RAIL_Z));
        /* Up the slope onto the step, and back down off it. */
        CHECK_EQ_INT(rail_link(&s_w, dx, L, dz, f, &nx, &ny, &nz), 1);
        CHECK_EQ_INT(nx == 2 * dx && ny == L + 1 && nz == 2 * dz, 1);
        CHECK_EQ_INT(rail_link(&s_w, 2 * dx, L + 1, 2 * dz, f ^ 1, &nx, &ny, &nz), 1);
        CHECK_EQ_INT(nx == dx && ny == L && nz == dz, 1);
        CHECK_EQ_INT(rail_link(&s_w, dx, L, dz, f ^ 1, &nx, &ny, &nz), 1);
        CHECK_EQ_INT(nx == 0 && ny == L && nz == 0, 1);
        CHECK_EQ_INT(rail_links(&s_w, dx, L, dz), 2);
        CHECK_EQ_INT(rail_links(&s_w, 0, L, 0), 2);
    }

    /* A flat rail beside a step does not reach the rail on top: only a
     * slope's high end climbs. */
    ground();
    world_set(&s_w, 1, L, 0, BLOCK_STONE);
    world_set(&s_w, 0, L, 0, BLOCK_RAIL + RAIL_X);
    world_set(&s_w, 1, L + 1, 0, BLOCK_RAIL + RAIL_X);
    CHECK_EQ_INT(rail_link(&s_w, 0, L, 0, FACE_POS_X, &nx, &ny, &nz), 0);
    CHECK_EQ_INT(rail_link(&s_w, 1, L + 1, 0, FACE_NEG_X, &nx, &ny, &nz), 0);
    /* Nor does a slope climb toward a rail that is level with it. */
    world_set(&s_w, 0, L, 0, BLOCK_RAIL + RAIL_UP_PX);
    world_set(&s_w, 1, L, 0, BLOCK_RAIL + RAIL_X);
    world_set(&s_w, 1, L + 1, 0, BLOCK_AIR); /* nothing up where it climbs to */
    CHECK_EQ_INT(rail_link(&s_w, 0, L, 0, FACE_POS_X, &nx, &ny, &nz), 0);
}

/* A rail goes down like a torch, on solid ground, out of water; it goes
 * when the block under it does. */
static void test_rail_place(void)
{
    Player far = { 30.5f, (float)L, 30.5f, 0.0f, true }, on = { 2.5f, (float)L, 0.5f, 0.0f, true };
    RayHit top = { 2, L - 1, 0, FACE_POS_Y, 1.0f };
    int x, y, z;

    ground();
    CHECK_EQ_INT(place_block(&s_w, &on, &top, BLOCK_RAIL, &x, &y, &z), 1); /* under the player's feet */
    CHECK_EQ_INT(x == 2 && y == L && z == 0, 1);
    CHECK_EQ_INT(at(2, L, 0), BLOCK_RAIL);
    world_set(&s_w, 2, L, 0, BLOCK_WATER);
    CHECK_EQ_INT(place_block(&s_w, &far, &top, BLOCK_RAIL, &x, &y, &z), 0);
    world_set(&s_w, 2, L, 0, BLOCK_AIR);
    world_set(&s_w, 2, L - 1, 0, BLOCK_AIR);
    {
        RayHit side = { 1, L, 0, FACE_POS_X, 1.0f }; /* against a block beside a hole */

        world_set(&s_w, 1, L, 0, BLOCK_STONE);
        CHECK_EQ_INT(place_block(&s_w, &far, &side, BLOCK_RAIL, &x, &y, &z), 0);
    }

    ground();
    for (x = 0; x <= 2; x++)
        rail_lay(&s_w, x, L, 0, EAST);
    CHECK_EQ_INT(world_break(&s_w, 1, L - 1, 0), 1);
    CHECK_EQ_INT(at(1, L, 0), BLOCK_AIR);
    CHECK_EQ_INT(at(0, L, 0), BLOCK_RAIL + RAIL_X);
    CHECK_EQ_INT(rail_links(&s_w, 0, L, 0), 0);
    CHECK_EQ_INT(world_break(&s_w, 2, L, 0), 1); /* a rail itself */
    CHECK_EQ_INT(at(2, L, 0), BLOCK_AIR);
    CHECK_EQ_INT(at(2, L - 1, 0), BLOCK_STONE);
}

/* One quad seen from above and below, just over the floor; its picture
 * turned along the rail; a slope's quad climbs a block. */
static void test_rail_mesh(void)
{
    MeshVertex v[MESH_RAIL_VERTS];
    float uv[4];
    int s, i, bad;

    CHECK_EQ_INT(mesh_rail(v, 0.0f, 0.0f, 0.0f, BLOCK_STONE, 0.0f), 0);
    CHECK_EQ_INT(mesh_block(v, 0.0f, 0.0f, 0.0f, BLOCK_RAIL), MESH_RAIL_VERTS);
    for (s = 0; s < RAIL_SHAPES; s++) {
        int b = BLOCK_RAIL + s, e0 = rail_end(b, 0), e1 = rail_end(b, 1);

        CHECK_EQ_INT(mesh_rail(v, 3.0f, 5.0f, 7.0f, b, 0.25f), MESH_RAIL_VERTS);
        blocktex_tile_uv(block_face_tile(b, FACE_POS_Y), uv);
        bad = 0;
        for (i = 0; i < MESH_RAIL_VERTS; i++) {
            float qx = v[i].x - 3.0f, qy = v[i].y - 5.0f, qz = v[i].z - 7.0f;
            bool right = fabsf(v[i].u - uv[2]) < 1e-4f, left = fabsf(v[i].u - uv[0]) < 1e-4f;
            bool top = fabsf(v[i].v - uv[3]) < 1e-4f, bottom = fabsf(v[i].v - uv[1]) < 1e-4f;
            float high = MESH_RAIL_HIGH;

            bad += v[i].t != 0.25f || !(right || left) || !(top || bottom);
            if (rail_rise(b) >= 0) { /* the high end a block up */
                int f = rail_rise(b);
                float far_ = f == FACE_POS_X ? qx : f == FACE_NEG_X ? 1.0f - qx : f == FACE_POS_Z ? qz : 1.0f - qz;

                high += far_;
                bad += top != (far_ > 0.5f); /* the tile's top edge at the high end */
            }
            bad += fabsf(qy - high) > 1e-4f;
            if (s >= RAIL_PX_PZ && s <= RAIL_PX_NZ) {
                /* The curve runs from the tile's bottom edge round to its
                 * right edge: that corner of the tile is the cell's corner
                 * between the rail's two ends, the top left the far one. */
                bool px = rail_has_end(b, FACE_POS_X), pz = rail_has_end(b, FACE_POS_Z);
                bool here = (qx > 0.5f) == px && (qz > 0.5f) == pz;

                if (right && bottom)
                    bad += !here;
                if (left && top)
                    bad += here || (qx > 0.5f) == px || (qz > 0.5f) == pz;
            } else if (s == RAIL_Z) { /* the bars run along v: the tile's top toward -z */
                bad += top != (qz < 0.5f);
            } else if (s == RAIL_X) { /* ...toward +x */
                bad += top != (qx > 0.5f);
            }
            (void)e0;
            (void)e1;
        }
        CHECK_EQ_INT(bad, 0);
    }
}

/* The straight tile's bars run its whole height at columns 2-3 and 12-13,
 * cut out between; the corner's meet its bottom edge at those columns and
 * its right edge at those rows. The ride icons are see-through round; the
 * cart's side is solid. */
static void test_rail_tiles(void)
{
    static const int k_bar[4] = { 2, 3, 12, 13 };
    int k, y, x, clear = 0;

    blocktex_build(s_atlas);
    for (k = 0; k < 4; k++) {
        for (y = 0; y < BLOCKTEX_TILE; y++)
            CHECK_EQ_INT(solid_texel(TILE_RAIL, k_bar[k], y), 1);
        CHECK_EQ_INT(solid_texel(TILE_RAIL_CORNER, k_bar[k], BLOCKTEX_TILE - 1), 1);
        CHECK_EQ_INT(solid_texel(TILE_RAIL_CORNER, BLOCKTEX_TILE - 1, k_bar[k]), 1);
        CHECK_EQ_INT(solid_texel(TILE_RAIL_CORNER, k_bar[k], 0), 0); /* not along the top edge */
        CHECK_EQ_INT(solid_texel(TILE_RAIL_CORNER, 0, k_bar[k]), 0); /* nor the left */
    }
    for (x = 4; x <= 11; x++)
        clear += !solid_texel(TILE_RAIL, x, 0) && !solid_texel(TILE_RAIL, x, 3);
    CHECK_EQ_INT(clear, 8); /* the ground shows between the bars, between the ties */
    CHECK_EQ_INT(solid_texel(TILE_RAIL, 7, 1), 1); /* a tie */
    CHECK_EQ_INT(solid_texel(TILE_BOAT, 0, 0) || solid_texel(TILE_MINECART, 0, 0), 0);
    CHECK_EQ_INT(solid_texel(TILE_BOAT, 7, 9) && solid_texel(TILE_MINECART, 7, 8), 1);
    clear = 0;
    for (y = 0; y < BLOCKTEX_TILE; y++)
        for (x = 0; x < BLOCKTEX_TILE; x++)
            clear += !solid_texel(TILE_CART_SIDE, x, y);
    CHECK_EQ_INT(clear, 0);
    CHECK_EQ_INT(item_tile(ITEM_BOAT), TILE_BOAT);
    CHECK_EQ_INT(item_tile(ITEM_MINECART), TILE_MINECART);
    CHECK_EQ_INT(item_is(ITEM_BOAT) && item_is(ITEM_MINECART), 1);
    CHECK_EQ_INT(ITEM_END < ITEM_ID_BAD, 1); /* a slot is 16 bits in world.dat (overnight 11-30: ids) */
}

/* Sixteen rails from six cobblestone and a stick; a minecart from five
 * cobblestone; a boat from five planks. */
static void test_rail_recipes(void)
{
#define CO BLOCK_COBBLESTONE
#define PL BLOCK_PLANKS
#define NO BLOCK_AIR
    static const int k_rail[CRAFT_CELLS] = { CO, NO, CO, CO, ITEM_STICK, CO, CO, NO, CO };
    static const int k_cart[CRAFT_CELLS] = { CO, NO, CO, CO, CO, CO, NO, NO, NO };
    static const int k_boat[CRAFT_CELLS] = { NO, NO, NO, PL, NO, PL, PL, PL, PL };
    static const int k_not[CRAFT_CELLS] = { CO, NO, CO, CO, NO, CO, CO, NO, CO };
    const Recipe *r;

    r = recipe_match(k_rail);
    CHECK_EQ_INT(r != NULL && r->out == BLOCK_RAIL && r->n == 16, 1);
    r = recipe_match(k_cart);
    CHECK_EQ_INT(r != NULL && r->out == ITEM_MINECART && r->n == 1, 1);
    r = recipe_match(k_boat);
    CHECK_EQ_INT(r != NULL && r->out == ITEM_BOAT && r->n == 1, 1);
    CHECK_EQ_INT(recipe_match(k_not) == NULL, 1); /* no stick: nothing */
    CHECK_EQ_INT(recipe_at(recipe_count() - recipe_blk_count() - recipe_shape_count() - 16 - 3 /* 9-08: the new swords */ - 2 - 1 /* bkt-: the bucket */ - 4)->out, BLOCK_RAIL); /* after every older one; row 7-10's sign after it */
#undef CO
#undef PL
#undef NO
}

void test_rail(void)
{
    test_rail_ids();
    test_rail_line();
    test_rail_corner();
    test_rail_slope();
    test_rail_place();
    test_rail_mesh();
    test_rail_tiles();
    test_rail_recipes();
}
