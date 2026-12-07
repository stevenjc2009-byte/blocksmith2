#include <math.h>
#include <string.h>

#include "arrow.h"
#include "block.h"
#include "blocktex.h"
#include "blocktex_internal.h"
#include "chunk.h"
#include "chunk_state.h"
#include "creature.h"
#include "dropped.h"
#include "item.h"
#include "mine.h"
#include "pet.h"
#include "place.h"
#include "recipe.h"
#include "shape.h"
#include "shape_mesh.h"
#include "shape_world.h"
#include "snow.h"
#include "terrain.h"
#include "test.h"
#include "test_world1.h"
#include "tool.h"
#include "use.h"
#include "worldgen.h"

/* WORLD-3: snow layers and snowballs (snow.h): the layer's id, looks and
 * boxes, its drops, stacking it up to a snow block, the layer new snowy
 * land gets, its sides hidden by a layer beside it, a pet still finding
 * snowy grass under one; the snowball's picture, stack, throw, harmless
 * knock, and the two recipes. */

#define L 20 /* the floor's top layer */
#define LAYER BLOCK_SNOW_LAYER

static World s_w;
static Dropped s_d;
static Creatures s_cs;
static Chunk s_c;
static MeshVertex s_v[16 * MESH_FACE_VERTS];
static const Chunk *const k_none[NB_COUNT] = { NULL, NULL, NULL, NULL };

static const GameRules SURV = { GAMEMODE_SURVIVAL, DEATH_NORMAL };
static const GameRules CREA = { GAMEMODE_CREATIVE, DEATH_NORMAL };

static int dropped_of(int id)
{
    int k, n = 0;

    for (k = 0; k < DROPPED_MAX; k++)
        if (s_d.d[k].live && s_d.d[k].id == id)
            n += s_d.d[k].count;
    return n;
}

static void snow_t_block(void)
{
    ShapeBox b[SHAPE_BOXES_MAX];
    int s, n;

    CHECK_EQ_INT(LAYER, 255); /* the one id left */
    CHECK_EQ_INT(BLOCK_COUNT, 256);
    CHECK_EQ_INT(block_id_ok(LAYER), 1);
    CHECK_EQ_INT(shape_kind(LAYER), SHAPE_LAYER);
    CHECK_EQ_INT(shape_base(LAYER), BLOCK_SNOW);
    CHECK_EQ_INT(block_solid(LAYER) && !block_opaque(LAYER), 1);
    CHECK_EQ_INT(block_face_tile(LAYER, FACE_POS_Y), TILE_SNOW);
    CHECK_EQ_INT(block_face_tile(LAYER, FACE_POS_X), TILE_SNOW);
    CHECK_NEAR(mine_time(LAYER), mine_time(BLOCK_SNOW), 1e-6);
    CHECK_EQ_INT(tool_wants(LAYER), TOOL_SHOVEL);
    CHECK_EQ_INT(tool_harvests(LAYER, BLOCK_AIR), 1); /* by hand too */
    CHECK_EQ_INT(item_drop_of(LAYER), ITEM_SNOWBALL);
    CHECK_EQ_INT(place_needs_top(LAYER), 1);
    for (s = 0; s <= SNOW_LAYER_TOP; s++) {
        CHECK_EQ_INT(snow_layers(LAYER, s), s + 1);
        n = shape_parts(LAYER, s, 0, b);
        CHECK_EQ_INT(n, 1);
        CHECK_NEAR(b[0].lo[1], 0.0, 1e-6);
        CHECK_NEAR(b[0].hi[1], (s + 1) * 2 / 16.0, 1e-6);
        CHECK_NEAR(b[0].lo[0] + b[0].lo[2], 0.0, 1e-6); /* the whole cell across */
        CHECK_NEAR(b[0].hi[0] + b[0].hi[2], 2.0, 1e-6);
        n = shape_boxes(LAYER, s, 0, b);
        CHECK_EQ_INT(n, s == 0 ? 0 : 1); /* one layer is walked through */
        if (n == 1)
            CHECK_NEAR(b[0].hi[1], s * 2 / 16.0, 1e-6);
    }
    CHECK_EQ_INT(snow_layers(BLOCK_SNOW, 0), 0);
    CHECK_EQ_INT(snow_layers(BLOCK_STONE, 3), 0);
    n = shape_item(LAYER, b);
    CHECK_EQ_INT(n, 1);
    CHECK_NEAR(b[0].hi[1], 2 / 16.0, 1e-6);
    CHECK_EQ_INT(shape_icon_texel(LAYER, 5, 15), 1);
    CHECK_EQ_INT(shape_icon_texel(LAYER, 5, 10), 1); /* tall enough to show above the count */
    CHECK_EQ_INT(shape_icon_texel(LAYER, 5, 9), 0);  /* and still lower than a slab */
    CHECK_EQ_INT(shape_place_state(LAYER, 1.0f, FACE_POS_Y, 0.0f), 0);
}

static void snow_t_drops(void)
{
    dropped_init(&s_d);
    CHECK_EQ_INT(use_broke_cell(&s_d, &SURV, 7u, 0, L, 0, LAYER, 4, BLOCK_AIR, ITEM_WOOD_SHOVEL) >= 1, 1);
    CHECK_EQ_INT(dropped_of(ITEM_SNOWBALL), 5); /* a ball a layer */
    CHECK_EQ_INT(dropped_of(LAYER), 0);
    dropped_init(&s_d);
    use_broke_cell(&s_d, &SURV, 7u, 0, L, 0, LAYER, 0, BLOCK_AIR, BLOCK_AIR);
    CHECK_EQ_INT(dropped_of(ITEM_SNOWBALL), 1);
    dropped_init(&s_d);
    use_broke_cell(&s_d, &CREA, 7u, 0, L, 0, LAYER, 4, BLOCK_AIR, BLOCK_AIR);
    CHECK_EQ_INT(dropped_of(ITEM_SNOWBALL), 0);
    dropped_init(&s_d); /* the ground under it broken: its ball too */
    use_broke_cell(&s_d, &SURV, 7u, 0, L, 0, BLOCK_DIRT, 0, LAYER, ITEM_WOOD_SHOVEL);
    CHECK_EQ_INT(dropped_of(ITEM_SNOWBALL), 1);
    dropped_init(&s_d); /* a snow block still drops itself */
    use_broke_cell(&s_d, &SURV, 7u, 0, L, 0, BLOCK_SNOW, 0, BLOCK_AIR, ITEM_WOOD_SHOVEL);
    CHECK_EQ_INT(dropped_of(BLOCK_SNOW), 1);
}

/* Put b down on top of (x, y, z) from well away. */
static bool put_on(int b, int x, int y, int z, int face, float px)
{
    Player p = { px, (float)(L + 1), 10.5f, 0.0f, false };
    Camera cam = { 0.0f, (float)L + 2.6f, 0.0f, 0.0f, -0.5f };
    RayHit hit = { x, y, z, face, 2.0f };
    int ox, oy, oz;

    return place_hit(&s_w, &p, &cam, &hit, b, &ox, &oy, &oz);
}

static void snow_t_stack(void)
{
    int s;

    test_world_cleared(&s_w);
    world_set(&s_w, 0, L, 0, BLOCK_STONE);
    world_set(&s_w, 1, L + 1, 0, BLOCK_STONE);
    CHECK_EQ_INT(put_on(LAYER, 0, L, 0, FACE_POS_Y, 10.5f), 1);
    CHECK_EQ_INT(world_get(&s_w, 0, L + 1, 0), LAYER);
    CHECK_EQ_INT(world_shape_state(&s_w, 0, L + 1, 0), 0);
    for (s = 1; s <= SNOW_LAYER_TOP; s++) { /* on its top: one more each */
        CHECK_EQ_INT(put_on(LAYER, 0, L + 1, 0, FACE_POS_Y, 10.5f), 1);
        CHECK_EQ_INT(world_get(&s_w, 0, L + 1, 0), LAYER);
        CHECK_EQ_INT(world_shape_state(&s_w, 0, L + 1, 0), s);
        CHECK_EQ_INT(world_get(&s_w, 0, L + 2, 0), BLOCK_AIR);
    }
    CHECK_EQ_INT(put_on(LAYER, 0, L + 1, 0, FACE_POS_Y, 10.5f), 1); /* the eighth: a whole block */
    CHECK_EQ_INT(world_get(&s_w, 0, L + 1, 0), BLOCK_SNOW);
    CHECK_EQ_INT(world_shape_state(&s_w, 0, L + 1, 0), 0);
    world_set(&s_w, 0, L + 1, 0, BLOCK_AIR); /* against the side of the block beside: into the cell */
    world_set_shape(&s_w, 0, L + 1, 0, LAYER, 2);
    CHECK_EQ_INT(put_on(LAYER, 1, L + 1, 0, FACE_NEG_X, 10.5f), 1);
    CHECK_EQ_INT(world_get(&s_w, 0, L + 1, 0), LAYER);
    CHECK_EQ_INT(world_shape_state(&s_w, 0, L + 1, 0), 3);
    CHECK_EQ_INT(snow_layer_add(&s_w, NULL, 0, L, 0), 0); /* stone holds no layer */
    CHECK_EQ_INT(world_get(&s_w, 0, L, 0), BLOCK_STONE);
    {
        Player in = { 0.5f, (float)L + 1.2f, 0.5f, 0.0f, false };

        CHECK_EQ_INT(snow_layer_add(&s_w, &in, 0, L + 1, 0), 0); /* not up into the player */
        CHECK_EQ_INT(world_shape_state(&s_w, 0, L + 1, 0), 3);
    }
    world_set_shape(&s_w, 0, L + 1, 0, LAYER, SNOW_LAYER_TOP);
    {
        Player in = { 0.5f, (float)L + 1.9f, 0.5f, 0.0f, false };

        CHECK_EQ_INT(snow_layer_add(&s_w, &in, 0, L + 1, 0), 0); /* nor a whole block */
        CHECK_EQ_INT(world_get(&s_w, 0, L + 1, 0), LAYER);
    }
}

/* Is column (x, z) of s_c open to the sky above y? */
static bool open_above(int x, int y, int z)
{
    for (y++; y < WORLD_HEIGHT; y++)
        if (s_c.blocks[y][z][x] != BLOCK_AIR)
            return false;
    return true;
}

static void snow_t_gen(void)
{
    static const uint32_t seeds[3] = { 2026u, 1u, 77u };
    int k, layers = 0, chunks = 0;

    for (k = 0; k < 3; k++) {
        int bx, bz, found = 0;

        for (bz = -40; bz <= 40 && found < 2; bz++)
            for (bx = -40; bx <= 40 && found < 2; bx++) {
                int cx = bx * 4, cz = bz * 4, x, y, z;

                if (terrain_biome(seeds[k], cx * CHUNK_SIZE + 8, cz * CHUNK_SIZE + 8) != BIOME_SNOWY_PLAINS)
                    continue;
                found++;
                chunks++;
                world_gen_chunk(&s_c, seeds[k], cx, cz);
                for (z = 0; z < CHUNK_SIZE; z++)
                    for (x = 0; x < CHUNK_SIZE; x++)
                        for (y = 1; y + 1 < WORLD_HEIGHT; y++) {
                            int b = s_c.blocks[y][z][x];

                            if (b == LAYER) {
                                layers++;
                                CHECK_EQ_INT(s_c.blocks[y - 1][z][x], BLOCK_SNOWY_GRASS);
                                CHECK_EQ_INT(chunk_state(&s_c, x, y, z), 0);
                                CHECK_EQ_INT(open_above(x, y, z), 1);
                            } else if (b == BLOCK_SNOWY_GRASS && s_c.blocks[y + 1][z][x] == BLOCK_AIR &&
                                       open_above(x, y, z)) {
                                CHECK_EQ_INT(b, LAYER); /* bare snowy grass under the sky */
                            }
                        }
            }
    }
    CHECK_EQ_INT(chunks >= 3, 1);
    CHECK_EQ_INT(layers >= chunks * 64, 1);
}

static void snow_t_gen_only_snowy(void)
{
    int x, y, z, other = 0;

    world_gen_chunk(&s_c, 2026u, 0, 0); /* the spawn: no snow there */
    for (y = 0; y < WORLD_HEIGHT; y++)
        for (z = 0; z < CHUNK_SIZE; z++)
            for (x = 0; x < CHUNK_SIZE; x++)
                other += s_c.blocks[y][z][x] == LAYER && (y == 0 || s_c.blocks[y - 1][z][x] != BLOCK_SNOWY_GRASS);
    CHECK_EQ_INT(other, 0);
}

static int cell_verts(int x)
{
    return shape_mesh_cell(&s_c, k_none, x, L, 1, 1 << FACE_NEG_Y, NULL, 0.0f, 0.0f, 0.0f);
}

static void snow_t_mesh(void)
{
    memset(&s_c, 0, sizeof s_c);
    chunk_state_clear(&s_c);
    chunk_set(&s_c, 1, L, 1, LAYER);
    CHECK_EQ_INT(cell_verts(1), 5 * MESH_FACE_VERTS); /* alone: its top and four sides */
    chunk_set(&s_c, 2, L, 1, LAYER);
    CHECK_EQ_INT(cell_verts(1), 4 * MESH_FACE_VERTS); /* a layer as tall beside it: that side hidden */
    CHECK_EQ_INT(cell_verts(2), 4 * MESH_FACE_VERTS);
    chunk_state_set(&s_c, 1, L, 1, 3);
    CHECK_EQ_INT(cell_verts(1), 5 * MESH_FACE_VERTS); /* taller than its neighbour: shown */
    CHECK_EQ_INT(cell_verts(2), 4 * MESH_FACE_VERTS); /* lower: hidden */
    CHECK_EQ_INT(shape_mesh_cell(&s_c, k_none, 1, L, 1, 1 << FACE_NEG_Y, s_v, 0.0f, 0.0f, 0.0f),
                 5 * MESH_FACE_VERTS);
}

static void snow_t_pet(void)
{
    float y = 0.0f;

    test_world_cleared(&s_w);
    world_set(&s_w, 3, L, 3, BLOCK_SNOWY_GRASS);
    world_set(&s_w, 3, L + 1, 3, LAYER);
    CHECK_EQ_INT(pet_spot(&s_w, 3, 3, true, &y), 1); /* the snowy grass under the layer */
    CHECK_NEAR(y, L + 1, 1e-6);
}

static void snow_t_ball(void)
{
    int x, y, solid = 0;

    CHECK_EQ_INT(item_is(ITEM_SNOWBALL), 1);
    CHECK_EQ_INT(item_tile(ITEM_SNOWBALL), TILE_SNOWBALL);
    CHECK_EQ_INT(item_count_max(ITEM_SNOWBALL), SNOWBALL_STACK);
    CHECK_EQ_INT(TILE_SNOWBALL >= TILE_W1_FIRST && TILE_W1_END <= TILE_VILL_FIRST, 1);
    for (y = 0; y < 16; y++)
        for (x = 0; x < 16; x++)
            solid += (blocktex_world1_texel(TILE_SNOWBALL, x, y) & 0xFFu) != 0;
    CHECK_EQ_INT(solid >= 40 && solid <= 160, 1); /* a ball, the corners clear */
    CHECK_EQ_INT(blocktex_world1_texel(TILE_SNOWBALL, 0, 0) & 0xFFu, 0u);
    CHECK_EQ_INT(blocktex_world1_texel(TILE_SNOWBALL, 7, 7) & 0xFFu, 0xFFu);
    CHECK_EQ_INT(blocktex_world1_texel(TILE_W1_END, 7, 7), 0u);
}

static void snow_t_throw(void)
{
    static const float east[3] = { 1.0f, 0.0f, 0.0f };
    Arrows a;
    Hotbar hb;
    Creature *c;
    float uv[4];
    int xp = 0;

    hotbar_init(&hb);
    hb.block[2] = ITEM_SNOWBALL;
    hb.count[2] = 3;
    hb.chosen = 0;
    arrows_init(&a);
    CHECK_EQ_INT(snowball_throw(&a, &hb, true, 0.5f, 0.8f, 0.5f, east), 0); /* grass in the hand */
    CHECK_EQ_INT(arrows_live(&a), 0);
    hb.chosen = 2;
    CHECK_EQ_INT(snowball_throw(&a, &hb, true, 0.5f, 0.8f, 0.5f, east), 1);
    CHECK_EQ_INT(hb.count[2], 2);
    CHECK_EQ_INT(arrows_live(&a), 1);
    CHECK_EQ_INT(a.a[0].snow, 1);
    CHECK_NEAR(a.a[0].vx, SNOWBALL_SPEED, 1e-4);
    CHECK_EQ_INT(snowball_throw(&a, &hb, true, 0.5f, 0.8f, 0.5f, east), 0); /* cooling down */
    CHECK_EQ_INT(hb.count[2], 2);
    a.cool = 0.0f;
    CHECK_EQ_INT(snowball_throw(&a, &hb, false, 0.5f, 0.8f, 0.5f, east), 1); /* creative: none taken */
    CHECK_EQ_INT(hb.count[2], 2);
    CHECK_EQ_INT(arrow_fire(&a, 0.5f, 0.8f, 0.5f, east), 0); /* the cooldown is shared */
    a.cool = 0.0f;
    CHECK_EQ_INT(arrow_fire(&a, 0.5f, 0.8f, 0.5f, east), 1);
    CHECK_EQ_INT(a.a[2].snow, 0); /* an arrow is no snowball */
    /* drawn with the snowball's tile, an arrow with its own */
    arrows_init(&a);
    snowball_throw(&a, &hb, true, 0.5f, 0.8f, 0.5f, east);
    {
        Camera cam = { 0.0f, 0.8f, 3.0f, 0.0f, 0.0f };
        MeshVertex v[ARROW_VERTS_MAX];

        CHECK_EQ_INT(arrows_build(&a, &cam, 0.0f, v), MESH_FACE_VERTS);
        blocktex_tile_uv(TILE_SNOWBALL, uv);
        CHECK_EQ_INT(fabsf(v[0].u - uv[0]) < 1e-6f || fabsf(v[0].u - uv[2]) < 1e-6f, 1);
        CHECK_EQ_INT(fabsf(v[0].v - uv[1]) < 1e-6f || fabsf(v[0].v - uv[3]) < 1e-6f, 1);
    }
    /* a hit: knocked back, no harm, no drops */
    test_world_cleared(&s_w);
    creatures_init(&s_cs);
    dropped_init(&s_d);
    c = &s_cs.c[0];
    c->live = true;
    c->kind = CREATURE_PIG;
    c->x = 4.0f;
    c->y = 0.0f;
    c->z = 0.5f;
    c->t = -1.0f;
    c->rng = 99u;
    arrows_init(&a);
    hb.count[2] = 5;
    snowball_throw(&a, &hb, true, 0.5f, 0.8f, 0.5f, east);
    CHECK_EQ_INT(arrows_step(&a, &s_w, &s_cs, &s_d, &SURV, 0.2f, &xp), 1);
    CHECK_EQ_INT(arrows_live(&a), 0);
    CHECK_EQ_INT(c->live, 1);
    CHECK_EQ_INT(c->harm, 0);
    CHECK_EQ_INT(c->vx > 0.0f, 1);
    CHECK_EQ_INT(c->hurt > 0.0f, 1);
    CHECK_EQ_INT(dropped_of(ITEM_RAW_PORK), 0);
    CHECK_EQ_INT(xp, 0);
}

static void snow_t_recipes(void)
{
    int g[9] = { ITEM_SNOWBALL, ITEM_SNOWBALL, BLOCK_AIR, ITEM_SNOWBALL, ITEM_SNOWBALL, BLOCK_AIR, BLOCK_AIR, BLOCK_AIR, BLOCK_AIR };
    int h[9] = { BLOCK_AIR, BLOCK_AIR, BLOCK_AIR, BLOCK_AIR, BLOCK_AIR, BLOCK_AIR, BLOCK_SNOW, BLOCK_SNOW, BLOCK_SNOW };
    const Recipe *r = recipe_match(g);

    CHECK_EQ_INT(r != NULL && r->out == BLOCK_SNOW && r->n == 1, 1);
    g[4] = BLOCK_AIR; /* three: nothing */
    CHECK_EQ_INT(recipe_match(g) == NULL || recipe_match(g)->out != BLOCK_SNOW, 1);
    r = recipe_match(h);
    CHECK_EQ_INT(r != NULL && r->out == LAYER && r->n == SNOW_LAYERS_MADE, 1);
    h[8] = BLOCK_AIR;
    CHECK_EQ_INT(recipe_match(h) == NULL || recipe_match(h)->out != LAYER, 1);
}

void test_snow(void)
{
    snow_t_block();
    snow_t_drops();
    snow_t_stack();
    snow_t_gen();
    snow_t_gen_only_snowy();
    snow_t_mesh();
    snow_t_pet();
    snow_t_ball();
    snow_t_throw();
    snow_t_recipes();
}
