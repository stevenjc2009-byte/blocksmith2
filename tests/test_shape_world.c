#include <math.h>
#include <string.h>

#include "block.h"
#include "camera.h"
#include "chunk.h"
#include "chunk_state.h"
#include "chunk_mesh.h"
#include "light.h"
#include "mesh.h"
#include "player.h"
#include "raycast.h"
#include "shape.h"
#include "shape_world.h"
#include "test.h"
#include "world.h"

/* shp-: the shaped blocks in the world (shape_world.h): putting one down
 * (which way, which half, two slabs into one block), opening and shutting,
 * the body meeting their boxes, not their cells (player.c), and the faces
 * drawn beside them (chunk_mesh.c), lit by their cell's torch and sky
 * light as a door is. Their own rules: test_shape.c. */

#define L 20 /* the floor's top layer */
#define TOL 1e-3f
#define DT (1.0f / 30.0f)

static World s_w;
static Chunk s_c;
static MeshVertex s_verts[64 * MESH_FACE_VERTS];
static const Chunk *const k_none[NB_COUNT] = { NULL, NULL, NULL, NULL };
static float s_top;

/* A stone floor, its top at L, under x and z -20 .. 19. */
static void floor_world(void)
{
    int x, z;

    test_world_cleared(&s_w);
    for (z = -20; z < 20; z++)
        for (x = -20; x < 20; x++)
            world_set(&s_w, x, L, z, BLOCK_STONE);
}

static Player at(float x, float y, float z)
{
    Player p = { x, y, z, 0.0f, false };

    return p;
}

/* Walk at (vx, vz) for secs; s_top is the highest the feet went. */
static void run(Player *p, float vx, float vz, float secs)
{
    int i, n = (int)(secs / DT + 0.5f);

    s_top = p->y;
    for (i = 0; i < n; i++) {
        player_step(p, &s_w, vx, vz, DT);
        CHECK_EQ_INT(player_fits(&s_w, p->x, p->y, p->z), 1); /* never inside one */
        if (p->y > s_top)
            s_top = p->y;
    }
}

/* Put b down aimed at face `face` of block (x, y, z), the eye at height
 * eye_y looking level along yaw, one block off. */
static bool put(int b, int x, int y, int z, int face, float yaw, float eye_y, int *px, int *py, int *pz)
{
    Player p = at(10.5f, (float)(L + 1), 10.5f); /* well away */
    Camera cam = { 0.0f, eye_y, 0.0f, yaw, 0.0f };
    RayHit hit = { x, y, z, face, 1.0f };

    return shape_place(&s_w, &p, &cam, &hit, b, px, py, pz);
}

static void shape_putting(void)
{
    int x, y, z, k;

    floor_world();
    /* On the floor's top: bottom half, its front toward the player. */
    for (k = 0; k < 4; k++) {
        float yaw = (float)k * 1.5707963f;

        CHECK_EQ_INT(put(BLOCK_OAK_STAIRS, 2 * k, L, 0, FACE_POS_Y, yaw, L + 1.6f, &x, &y, &z), 1);
        CHECK_EQ_INT(x == 2 * k && y == L + 1 && z == 0, 1);
        CHECK_EQ_INT(world_get(&s_w, x, y, z), BLOCK_OAK_STAIRS);
        CHECK_EQ_INT(world_shape_state(&s_w, x, y, z), (k + 1) & 3); /* as a chest turns */
    }
    /* Against a side: the half where the aim met it. */
    world_set(&s_w, 0, L + 1, 5, BLOCK_STONE);
    CHECK_EQ_INT(put(BLOCK_STONE_STAIRS, 0, L + 1, 5, FACE_POS_Z, 0.0f, L + 1.75f, &x, &y, &z), 1);
    CHECK_EQ_INT(x == 0 && y == L + 1 && z == 6, 1);
    CHECK_EQ_INT(world_shape_state(&s_w, x, y, z), 1 | SHAPE_TOP);
    CHECK_EQ_INT(put(BLOCK_STONE_STAIRS, 0, L + 1, 5, FACE_POS_X, 0.0f, L + 1.25f, &x, &y, &z), 1);
    CHECK_EQ_INT(world_shape_state(&s_w, x, y, z), 1);
    CHECK_EQ_INT(put(BLOCK_OAK_TRAPDOOR, 0, L + 1, 5, FACE_NEG_X, 0.0f, L + 1.9f, &x, &y, &z), 1);
    CHECK_EQ_INT(world_get(&s_w, -1, L + 1, 5) == BLOCK_OAK_TRAPDOOR && world_shape_state(&s_w, -1, L + 1, 5) == (1 | SHAPE_TOP), 1);

    /* Slabs: a second on the open half, or into the cell, makes the base. */
    CHECK_EQ_INT(put(BLOCK_OAK_SLAB, 0, L, -5, FACE_POS_Y, 0.0f, L + 1.6f, &x, &y, &z), 1);
    CHECK_EQ_INT(world_get(&s_w, 0, L + 1, -5) == BLOCK_OAK_SLAB && world_shape_state(&s_w, 0, L + 1, -5) == 0, 1);
    CHECK_EQ_INT(put(BLOCK_COBBLE_SLAB, 0, L + 1, -5, FACE_POS_Y, 0.0f, L + 1.6f, &x, &y, &z), 1);
    CHECK_EQ_INT(world_get(&s_w, 0, L + 2, -5), BLOCK_COBBLE_SLAB); /* another kind: on top */
    CHECK_EQ_INT(world_get(&s_w, 0, L + 1, -5), BLOCK_OAK_SLAB);
    CHECK_EQ_INT(put(BLOCK_OAK_SLAB, 0, L + 1, -5, FACE_POS_Y, 0.0f, L + 1.6f, &x, &y, &z), 1);
    CHECK_EQ_INT(x == 0 && y == L + 1 && z == -5, 1);
    CHECK_EQ_INT(world_get(&s_w, 0, L + 1, -5), BLOCK_PLANKS);
    CHECK_EQ_INT(world_shape_state(&s_w, 0, L + 1, -5), SHAPE_DOUBLE); /* fxs-: breaks into two slabs */
    CHECK_EQ_INT(world_set_shape(&s_w, 3, L + 1, -5, BLOCK_STONE_SLAB, SHAPE_TOP), 1);
    world_set(&s_w, 4, L + 1, -5, BLOCK_STONE);
    CHECK_EQ_INT(put(BLOCK_STONE_SLAB, 4, L + 1, -5, FACE_NEG_X, 0.0f, L + 1.2f, &x, &y, &z), 1);
    CHECK_EQ_INT(world_get(&s_w, 3, L + 1, -5), BLOCK_STONE); /* a double stone slab */
    CHECK_EQ_INT(world_set_shape(&s_w, 6, L + 1, -5, BLOCK_SANDSTONE_SLAB, SHAPE_TOP), 1);
    CHECK_EQ_INT(put(BLOCK_SANDSTONE_SLAB, 6, L + 1, -5, FACE_NEG_Y, 0.0f, L + 1.2f, &x, &y, &z), 1);
    CHECK_EQ_INT(world_get(&s_w, 6, L + 1, -5), BLOCK_SANDSTONE);
    {
        Player p = at(8.5f, (float)(L + 1), -4.5f); /* standing in it: no */
        Camera cam = { 8.5f, L + 2.6f, -2.0f, 0.0f, 0.0f };
        RayHit hit = { 8, L + 1, -5, FACE_POS_Y, 1.0f };

        world_set_shape(&s_w, 8, L + 1, -5, BLOCK_OAK_SLAB, 0);
        CHECK_EQ_INT(shape_place(&s_w, &p, &cam, &hit, BLOCK_OAK_SLAB, &x, &y, &z), 0);
        CHECK_EQ_INT(world_get(&s_w, 8, L + 1, -5), BLOCK_OAK_SLAB);
    }
    /* Links, from the world. */
    world_set(&s_w, 10, L + 1, 10, BLOCK_OAK_FENCE);
    world_set(&s_w, 11, L + 1, 10, BLOCK_STONE);
    world_set(&s_w, 10, L + 1, 9, BLOCK_OAK_FENCE);
    CHECK_EQ_INT(world_shape_links(&s_w, 10, L + 1, 10), (1 << FACE_POS_X) | (1 << FACE_NEG_Z));
    CHECK_EQ_INT(world_shape_links(&s_w, 11, L + 1, 10), 0);
}

static void shape_opening(void)
{
    Player p = at(10.5f, (float)(L + 1), 10.5f);

    floor_world();
    CHECK_EQ_INT(world_set_shape(&s_w, 0, L + 1, 0, BLOCK_OAK_TRAPDOOR, 1), 1);
    CHECK_EQ_INT(shape_toggle(&s_w, &p, 0, L + 1, 0), 1);
    CHECK_EQ_INT(world_shape_state(&s_w, 0, L + 1, 0), 1 | SHAPE_OPEN);
    CHECK_EQ_INT(shape_toggle(&s_w, &p, 0, L + 1, 0), 1);
    CHECK_EQ_INT(world_shape_state(&s_w, 0, L + 1, 0), 1);
    s_w.slots[world_slot(0)][world_slot(0)].changed = false; /* opened: kept when saved */
    CHECK_EQ_INT(shape_toggle(&s_w, &p, 0, L + 1, 0), 1);
    CHECK_EQ_INT(s_w.slots[world_slot(0)][world_slot(0)].changed, 1);
    CHECK_EQ_INT(shape_toggle(&s_w, &p, 0, L + 1, 0), 1);
    CHECK_EQ_INT(world_set_shape(&s_w, 2, L + 1, 0, BLOCK_OAK_FENCE_GATE, 2), 1);
    CHECK_EQ_INT(shape_toggle(&s_w, &p, 2, L + 1, 0), 1);
    CHECK_EQ_INT(world_shape_state(&s_w, 2, L + 1, 0), 2 | SHAPE_OPEN);
    CHECK_EQ_INT(shape_toggle(&s_w, &p, 0, L, 0), 0); /* stone */
    world_set(&s_w, 4, L + 1, 0, BLOCK_OAK_SLAB);
    CHECK_EQ_INT(shape_toggle(&s_w, &p, 4, L + 1, 0), 0);
    CHECK_EQ_INT(world_shape_state(&s_w, 4, L + 1, 0), 0);
    /* Standing in the open gate's way: it stays open. */
    p = at(2.5f, (float)(L + 1), 0.5f);
    CHECK_EQ_INT(player_fits(&s_w, p.x, p.y, p.z), 1);
    CHECK_EQ_INT(shape_toggle(&s_w, &p, 2, L + 1, 0), 0);
    CHECK_EQ_INT(world_shape_state(&s_w, 2, L + 1, 0), 2 | SHAPE_OPEN);
    /* Or an open trapdoor at head height, shutting on the head. */
    world_set_shape(&s_w, 6, L + 2, 0, BLOCK_OAK_TRAPDOOR, SHAPE_OPEN);
    p = at(6.5f, (float)(L + 1), 0.5f);
    CHECK_EQ_INT(shape_toggle(&s_w, &p, 6, L + 2, 0), 0);
    p = at(6.5f, (float)(L + 1), 3.5f);
    CHECK_EQ_INT(shape_toggle(&s_w, &p, 6, L + 2, 0), 1);
}

static void shape_walking(void)
{
    Player p;
    int x;

    floor_world();
    /* Stood on a bottom slab half a block up; a top slab a whole one; a
     * shut trapdoor three sixteenths; stairs' low step and high back. */
    world_set_shape(&s_w, 0, L + 1, 0, BLOCK_STONE_SLAB, 0);
    p = at(0.5f, L + 2.5f, 0.5f);
    run(&p, 0.0f, 0.0f, 1.0f);
    CHECK_EQ_INT(fabsf(p.y - (L + 1.5f)) < TOL && p.on_ground, 1);
    world_set_shape(&s_w, 2, L + 1, 0, BLOCK_STONE_SLAB, SHAPE_TOP);
    p = at(2.5f, L + 2.5f, 0.5f);
    run(&p, 0.0f, 0.0f, 1.0f);
    CHECK_EQ_INT(fabsf(p.y - (L + 2.0f)) < TOL, 1);
    world_set_shape(&s_w, 4, L + 1, 0, BLOCK_OAK_TRAPDOOR, 0);
    p = at(4.5f, L + 2.5f, 0.5f);
    run(&p, 0.0f, 0.0f, 1.0f);
    CHECK_EQ_INT(fabsf(p.y - (L + 1.0f + 3.0f / 16.0f)) < TOL, 1);
    world_set_shape(&s_w, 6, L + 1, 0, BLOCK_OAK_STAIRS, 0); /* front +x: back at -x */
    p = at(6.8f, L + 2.5f, 0.5f);
    run(&p, 0.0f, 0.0f, 1.0f);
    CHECK_EQ_INT(fabsf(p.y - (L + 1.5f)) < TOL, 1);
    p = at(6.2f, L + 2.5f, 0.5f);
    run(&p, 0.0f, 0.0f, 1.0f);
    CHECK_EQ_INT(fabsf(p.y - (L + 2.0f)) < TOL, 1);
    /* Walked onto a row of bottom slabs: up the half step. */
    for (x = 0; x < 8; x++)
        world_set_shape(&s_w, x, L + 1, -5, BLOCK_OAK_SLAB, 0);
    p = at(-1.5f, (float)(L + 1), -4.5f);
    run(&p, 2.0f, 0.0f, 2.0f);
    CHECK_EQ_INT(p.x > 1.0f && fabsf(p.y - (L + 1.5f)) < TOL, 1);
    /* A fence: stopped flush with its post, no hop over its 1.5. */
    world_set(&s_w, 0, L + 1, -8, BLOCK_OAK_FENCE);
    p = at(-1.5f, (float)(L + 1), -7.5f);
    run(&p, 2.0f, 0.0f, 2.0f);
    CHECK_EQ_INT(fabsf(p.x - (6.0f / 16.0f - PLAYER_HALF)) < TOL, 1);
    CHECK_EQ_INT(s_top < L + 1.0f + TOL, 1);
    /* Nor on a fence: put on top, it stands 1.5 up. */
    p = at(0.5f, L + 3.0f, -7.5f);
    run(&p, 0.0f, 0.0f, 1.0f);
    CHECK_EQ_INT(fabsf(p.y - (L + 2.5f)) < TOL, 1);
    /* A gate: shut, it stops the walk across its front; open, through. */
    world_set_shape(&s_w, 0, L + 1, -11, BLOCK_OAK_FENCE_GATE, 0);
    p = at(-1.5f, (float)(L + 1), -10.5f);
    run(&p, 2.0f, 0.0f, 2.0f);
    CHECK_EQ_INT(fabsf(p.x - (6.0f / 16.0f - PLAYER_HALF)) < TOL, 1);
    world_set_shape(&s_w, 0, L + 1, -11, BLOCK_OAK_FENCE_GATE, SHAPE_OPEN);
    run(&p, 2.0f, 0.0f, 1.0f);
    CHECK_EQ_INT(p.x > 1.5f, 1);
    /* A pane between two stones, a third over head height (or it is
     * hopped): a thin wall. */
    world_set(&s_w, 0, L + 1, -14, BLOCK_GLASS_PANE);
    world_set(&s_w, 0, L + 3, -14, BLOCK_STONE);
    world_set(&s_w, 0, L + 1, -15, BLOCK_STONE);
    world_set(&s_w, 0, L + 1, -13, BLOCK_STONE);
    p = at(-1.5f, (float)(L + 1), -13.5f);
    run(&p, 2.0f, 0.0f, 2.0f);
    CHECK_EQ_INT(fabsf(p.x - (7.0f / 16.0f - PLAYER_HALF)) < TOL, 1);
    /* A shut trapdoor at the bottom: hopped up onto and over. */
    world_set_shape(&s_w, 0, L + 1, -17, BLOCK_OAK_TRAPDOOR, 2);
    p = at(-1.5f, (float)(L + 1), -16.5f);
    run(&p, 2.0f, 0.0f, 2.0f);
    CHECK_EQ_INT(p.x > 1.5f, 1);
}

/* Faces beside a shaped block are drawn; its own sides hidden only by an
 * opaque block. */
static int faces(void)
{
    int n = chunk_mesh_count(&s_c, k_none);

    CHECK_EQ_INT(chunk_mesh_build(&s_c, k_none, 0.0f, 0.0f, s_verts, 64 * MESH_FACE_VERTS), n * MESH_FACE_VERTS);
    return n;
}

static void shape_drawn(void)
{
    chunk_clear(&s_c);
    chunk_set(&s_c, 5, 20, 5, BLOCK_STONE);
    chunk_set(&s_c, 6, 20, 5, BLOCK_STONE);
    CHECK_EQ_INT(faces(), 10);
    chunk_set(&s_c, 6, 20, 5, BLOCK_STONE_SLAB);
    CHECK_EQ_INT(faces(), 11); /* the stone's side shows; the slab's against it does not */
    CHECK_EQ_INT(chunk_face_visible(&s_c, k_none, 5, 20, 5, FACE_POS_X), 1);
    chunk_set(&s_c, 6, 20, 5, BLOCK_AIR);
    chunk_set(&s_c, 5, 21, 5, BLOCK_OAK_SLAB);
    CHECK_EQ_INT(faces(), 11);
    CHECK_EQ_INT(chunk_face_visible(&s_c, k_none, 5, 20, 5, FACE_POS_Y), 1);
    chunk_state_set(&s_c, 5, 21, 5, SHAPE_TOP);
    CHECK_EQ_INT(faces(), 12); /* an upper slab's bottom is off the cell's side */
    chunk_set(&s_c, 5, 21, 5, BLOCK_STONE_STAIRS);
    CHECK_EQ_INT(faces(), 6 + 11); /* two boxes, the half's bottom on the stone */
    chunk_set(&s_c, 5, 21, 5, BLOCK_AIR);
    chunk_set(&s_c, 6, 20, 5, BLOCK_OAK_SLAB);
    chunk_set(&s_c, 7, 20, 5, BLOCK_OAK_SLAB);
    CHECK_EQ_INT(faces(), 6 + 5 + 6); /* a slab hides no slab's side */
}

/* A slab shut in by stone: its cell has no sky, so its top is drawn dark
 * (a light t with no sky in it), not at the open sky's full light. */
static void shape_lit(void)
{
    int x, y, z, n, i, tops = 0;

    chunk_clear(&s_c);
    for (y = 20; y <= 22; y++)
        for (z = 4; z <= 6; z++)
            for (x = 4; x <= 6; x++)
                chunk_set(&s_c, x, y, z, BLOCK_STONE);
    chunk_set(&s_c, 5, 21, 5, BLOCK_OAK_SLAB);
    n = faces() * MESH_FACE_VERTS;
    for (i = 0; i < n; i++)
        if (fabsf(s_verts[i].y - 21.5f) < TOL) {
            tops++;
            CHECK_EQ_INT(light_t_sky(s_verts[i].t) < 0.5f, 1);
        }
    CHECK_EQ_INT(tops, MESH_FACE_VERTS); /* the slab's top, its only face */
}

void test_shape_world(void)
{
    shape_putting();
    shape_opening();
    shape_walking();
    shape_drawn();
    shape_lit();
}
