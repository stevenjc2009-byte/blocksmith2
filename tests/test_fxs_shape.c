#include <string.h>

#include "bed.h"
#include "block.h"
#include "block_door.h"
#include "body.h"
#include "camera.h"
#include "chunk.h"
#include "chunk_mesh.h"
#include "chunk_state.h"
#include "creature.h"
#include "dropped.h"
#include "gamemode.h"
#include "item.h"
#include "mesh.h"
#include "player.h"
#include "raycast.h"
#include "shape.h"
#include "shape_face.h"
#include "shape_world.h"
#include "survival.h"
#include "test.h"
#include "use.h"
#include "vehicle.h"
#include "water_mesh.h"
#include "water_rules.h"
#include "world.h"

/* fxs-: the shaped blocks' bug sweep. Water draws its face against a
 * shaped block that leaves the face open; a torch, a lantern and a drop
 * rest on a slab's top; the aim meets a shaped block's boxes, not its
 * cell; animals, boats, carts and a bed's spawn stand on its boxes; two
 * slabs break into two slabs; a full state table turns a place down
 * cleanly; a lantern stands in water; panes and fences put down side by
 * side join. */

#define L 20 /* the floor's top layer */
#define TOL 1e-3f
#define DT (1.0f / 30.0f)
#define VERTS (64 * MESH_FACE_VERTS)

static World s_w;
static Chunk s_c;
static MeshVertex s_v[VERTS];
static Creatures s_cs;
static Vehicles s_vs;
static Dropped s_d;
static const Chunk *const k_none[NB_COUNT] = { NULL, NULL, NULL, NULL };
static const GameRules k_survival = { GAMEMODE_SURVIVAL, DEATH_NORMAL };

/* A stone floor, its top at L, under x and z -20 .. 19. */
static void floor_world(void)
{
    int x, z;

    test_world_cleared(&s_w);
    for (z = -20; z < 20; z++)
        for (x = -20; x < 20; x++)
            world_set(&s_w, x, L, z, BLOCK_STONE);
}

/* Bug 1: a water source walled in by stone but for one side, b there. */
static int water_faces_beside(int b, int state)
{
    int x, z;

    chunk_clear(&s_c);
    for (z = 4; z <= 6; z++)
        for (x = 4; x <= 6; x++)
            chunk_set(&s_c, x, L, z, BLOCK_STONE);
    chunk_set(&s_c, 5, L + 1, 5, BLOCK_WATER);
    chunk_set(&s_c, 4, L + 1, 5, BLOCK_STONE);
    chunk_set(&s_c, 5, L + 1, 4, BLOCK_STONE);
    chunk_set(&s_c, 5, L + 1, 6, BLOCK_STONE);
    chunk_set(&s_c, 6, L + 1, 5, b);
    chunk_state_set(&s_c, 6, L + 1, 5, state);
    return water_mesh_count(&s_c, NULL);
}

static void fxs_water_face(void)
{
    CHECK_EQ_INT(water_faces_beside(BLOCK_STONE, 0), 1); /* the top only */
    CHECK_EQ_INT(water_faces_beside(BLOCK_STONE_SLAB, 0), 2); /* and the side over the slab */
    CHECK_EQ_INT(water_faces_beside(BLOCK_OAK_FENCE, 0), 2);
    CHECK_EQ_INT(water_faces_beside(BLOCK_GLASS_PANE, 0), 2);
    CHECK_EQ_INT(water_faces_beside(BLOCK_OAK_FENCE_GATE, 0), 2);
    CHECK_EQ_INT(water_faces_beside(BLOCK_OAK_TRAPDOOR, 0), 2);
    CHECK_EQ_INT(water_faces_beside(BLOCK_OAK_STAIRS, 2), 2); /* its low front toward the water */
    CHECK_EQ_INT(water_faces_beside(BLOCK_OAK_STAIRS, 0), 1); /* its full back: hidden */
    CHECK_EQ_INT(shape_face_full(BLOCK_OAK_SLAB, 0, FACE_NEG_Y), 1);
    CHECK_EQ_INT(shape_face_full(BLOCK_OAK_SLAB, 0, FACE_POS_Y), 0);
    CHECK_EQ_INT(shape_face_full(BLOCK_OAK_SLAB, SHAPE_TOP, FACE_POS_Y), 1);
    CHECK_EQ_INT(shape_face_full(BLOCK_OAK_SLAB, 0, FACE_POS_X), 0);
    CHECK_EQ_INT(shape_face_full(BLOCK_OAK_FENCE, 0, FACE_NEG_Y), 0);
    CHECK_EQ_INT(shape_face_full(BLOCK_STONE, 0, FACE_NEG_Y), 0); /* not shaped: not asked */
}

/* Bug 2: the lowest corner of the torch or lantern at (5, L + 1, 5) of a
 * chunk with b in state under it. */
static float stand_low(int b, int state, int stands)
{
    int n, i;
    float low = 1e9f;

    chunk_clear(&s_c);
    chunk_set(&s_c, 5, L, 5, b);
    chunk_state_set(&s_c, 5, L, 5, state);
    chunk_set(&s_c, 5, L + 1, 5, stands);
    n = chunk_mesh_build(&s_c, k_none, 0.0f, 0.0f, s_v, VERTS);
    for (i = 0; i < n; i++)
        if (s_v[i].x > 5.1f && s_v[i].x < 5.9f && s_v[i].z > 5.1f && s_v[i].z < 5.9f && s_v[i].y < low)
            low = s_v[i].y; /* not a block's corner: those are on the cell's edges */
    return low;
}

static void fxs_rest(void)
{
    DroppedItem *d;
    int k;

    CHECK_NEAR(stand_low(BLOCK_STONE, 0, BLOCK_TORCH), L + 1.0f, TOL);
    CHECK_NEAR(stand_low(BLOCK_STONE_SLAB, 0, BLOCK_TORCH), L + 0.5f, TOL);
    CHECK_NEAR(stand_low(BLOCK_STONE_SLAB, 0, BLOCK_LANTERN), L + 0.5f, TOL);
    CHECK_NEAR(stand_low(BLOCK_STONE_SLAB, SHAPE_TOP, BLOCK_TORCH), L + 1.0f, TOL);
    CHECK_NEAR(stand_low(BLOCK_OAK_TRAPDOOR, 0, BLOCK_TORCH), L + 3.0f / 16.0f, TOL);
    CHECK_NEAR(stand_low(BLOCK_OAK_STAIRS, SHAPE_TOP, BLOCK_LANTERN), L + 1.0f, TOL);
    CHECK_NEAR(shape_rest_top(BLOCK_DIRT, 0), 1.0f, TOL);
    /* A drop falls onto a bottom slab's top. */
    floor_world();
    world_set_shape(&s_w, 0, L + 1, 0, BLOCK_OAK_SLAB, 0);
    dropped_init(&s_d);
    dropped_pop(&s_d, 0.5f, L + 3.0f, 0.5f, BLOCK_DIRT, 1);
    d = &s_d.d[0];
    d->vx = d->vy = d->vz = 0.0f;
    for (k = 0; k < 90; k++)
        dropped_step(&s_d, &s_w, DT);
    CHECK_EQ_INT(d->live, 1);
    CHECK_NEAR(d->y, L + 1.5f, TOL);
}

/* Bug 3: the aim. */
static void fxs_aim(void)
{
    RayHit hit;

    floor_world();
    world_set_shape(&s_w, 0, L + 1, 0, BLOCK_STONE_SLAB, 0);
    world_set(&s_w, 3, L + 1, 0, BLOCK_STONE);
    /* Over a bottom slab's empty half: on to the stone behind. */
    CHECK_EQ_INT(raycast(&s_w, -1.5f, L + 1.75f, 0.5f, 1.0f, 0.0f, 0.0f, RAY_REACH, &hit), 1);
    CHECK_EQ_INT(hit.x == 3 && hit.y == L + 1 && hit.z == 0 && hit.face == FACE_NEG_X, 1);
    /* Through its side, low: the slab. */
    CHECK_EQ_INT(raycast(&s_w, -1.5f, L + 1.25f, 0.5f, 1.0f, 0.0f, 0.0f, RAY_REACH, &hit), 1);
    CHECK_EQ_INT(hit.x == 0 && hit.face == FACE_NEG_X, 1);
    CHECK_NEAR(hit.dist, 1.5f, TOL);
    /* From above: its top, half a block down the cell. */
    CHECK_EQ_INT(raycast(&s_w, 0.5f, L + 3.0f, 0.5f, 0.0f, -1.0f, 0.0f, RAY_REACH, &hit), 1);
    CHECK_EQ_INT(hit.x == 0 && hit.y == L + 1 && hit.face == FACE_POS_Y, 1);
    CHECK_NEAR(hit.dist, 1.5f, TOL);
    /* Past a lone fence's post, and on it. */
    world_set(&s_w, 0, L + 1, 4, BLOCK_OAK_FENCE);
    world_set(&s_w, 3, L + 1, 4, BLOCK_STONE);
    CHECK_EQ_INT(raycast(&s_w, -1.5f, L + 1.5f, 4.1f, 1.0f, 0.0f, 0.0f, RAY_REACH, &hit), 1);
    CHECK_EQ_INT(hit.x, 3);
    CHECK_EQ_INT(raycast(&s_w, -1.5f, L + 1.5f, 4.5f, 1.0f, 0.0f, 0.0f, RAY_REACH, &hit), 1);
    CHECK_EQ_INT(hit.x == 0 && hit.face == FACE_NEG_X, 1);
    CHECK_NEAR(hit.dist, 1.5f + 6.0f / 16.0f, TOL);
}

/* Bug 4: animals, boats, carts and a bed's spawn on a bottom slab. */
static void fxs_bodies(void)
{
    Creature *c = &s_cs.c[0];
    Survival s;
    Player p = { 99.0f, 99.0f, 99.0f, 0.0f, true };
    int x, z, k, i, kind;

    floor_world();
    for (z = -6; z <= 6; z++)
        for (x = -6; x <= 6; x++)
            world_set_shape(&s_w, x, L + 1, z, BLOCK_OAK_SLAB, 0);
    creatures_init(&s_cs);
    c->live = true;
    c->kind = CREATURE_PIG;
    c->x = 0.5f;
    c->y = L + 3.0f;
    c->z = 0.5f;
    c->t = -1.0f;
    c->lit_age = CREATURE_LIGHT_REFRESH;
    for (k = 0; k < 90; k++)
        creatures_step(&s_cs, &s_w, DT);
    CHECK_NEAR(c->y, L + 1.5f, TOL);
    CHECK_EQ_INT(creature_hits(c, &s_w, 0.5f, L + 1.5f, 0.5f), 0);
    CHECK_EQ_INT(creature_hits(c, &s_w, 0.5f, L + 1.25f, 0.5f), 1);
    for (kind = VEHICLE_BOAT; kind <= VEHICLE_CART; kind++) {
        vehicles_init(&s_vs);
        i = vehicle_add(&s_vs, &s_w, kind, 0.5f, L + 3.0f, 0.5f, 0.0f);
        CHECK_EQ_INT(i >= 0, 1);
        if (i < 0)
            continue;
        for (k = 0; k < 90; k++)
            vehicle_step(&s_vs.v[i], &s_w, 0.0f, 0.0f, DT);
        CHECK_NEAR(s_vs.v[i].y, L + 1.5f, TOL);
        CHECK_EQ_INT(vehicle_fits(&s_w, kind, 0.5f, L + 1.5f, 0.5f), 1);
    }
    /* A bed on the slabs: the player comes back on a slab's top. */
    world_set(&s_w, 0, L + 2, 0, BLOCK_BED);
    world_set(&s_w, block_face_dx(block_bed_face(BLOCK_BED)), L + 2, block_face_dz(block_bed_face(BLOCK_BED)),
              block_bed_other(BLOCK_BED));
    survival_init(&s, (float)L);
    s.bed = true;
    s.bed_x = 0;
    s.bed_y = L + 2;
    s.bed_z = 0;
    CHECK_EQ_INT(bed_spawn(&s, &s_w, &p), 1);
    CHECK_NEAR(p.y, L + 1.5f, TOL);
    CHECK_EQ_INT(player_fits(&s_w, p.x, p.y, p.z), 1);
}

/* Put b down aimed at the top of block (x, y, z), from well away. */
static bool put(int b, int x, int y, int z, float yaw, int *px, int *py, int *pz)
{
    Player p = { 10.5f, (float)(L + 1), 10.5f, 0.0f, false };
    Camera cam = { 0.0f, L + 1.6f, 0.0f, yaw, 0.0f };
    RayHit hit = { x, y, z, FACE_POS_Y, 1.0f };

    return shape_place(&s_w, &p, &cam, &hit, b, px, py, pz);
}

/* How many of id the drops hold. */
static int held(int id)
{
    int k, n = 0;

    for (k = 0; k < DROPPED_MAX; k++)
        if (s_d.d[k].live && s_d.d[k].id == id)
            n += s_d.d[k].count;
    return n;
}

/* Bug 5: two slabs of each material break into two slabs. */
static void fxs_double_slab(void)
{
    int i, base, stairs, slab, x, y, z;

    floor_world();
    for (i = 0; i < shape_materials(); i++) {
        shape_material(i, &base, &stairs, &slab);
        world_set_shape(&s_w, 2 * i, L + 1, 8, slab, 0);
        CHECK_EQ_INT(put(slab, 2 * i, L + 1, 8, 0.0f, &x, &y, &z), 1);
        CHECK_EQ_INT(world_get(&s_w, 2 * i, L + 1, 8), base);
        dropped_init(&s_d);
        use_broke_cell(&s_d, &k_survival, 1u, 2 * i, L + 1, 8, base, world_shape_state(&s_w, 2 * i, L + 1, 8),
                       BLOCK_AIR, ITEM_STONE_PICKAXE);
        CHECK_EQ_INT(held(slab), 2);
        CHECK_EQ_INT(held(item_drop_of(base)), 0);
        dropped_init(&s_d); /* a base block put down as itself breaks as itself */
        use_broke_cell(&s_d, &k_survival, 1u, 0, L, 0, base, 0, BLOCK_AIR, ITEM_STONE_PICKAXE);
        CHECK_EQ_INT(held(item_drop_of(base)), 1);
    }
}

/* Bug 6: a chunk whose state table is full. */
static void fxs_full_table(void)
{
    int x, y, z;

    floor_world();
    world_set(&s_w, 5, L + 1, 5, BLOCK_DANDELION);
    world_set_shape(&s_w, 7, L + 1, 7, BLOCK_OAK_SLAB, 0);
    world_set(&s_w, 9, L + 1, 9, BLOCK_OAK_TRAPDOOR);
    for (z = 0; z < CHUNK_SIZE; z++)
        for (x = 0; x < CHUNK_SIZE; x++)
            CHECK_EQ_INT(world_set_shape(&s_w, x, L + 5, z, BLOCK_OAK_TRAPDOOR, 1), 1);
    CHECK_EQ_INT(world_set_shape(&s_w, 1, L + 6, 1, BLOCK_OAK_TRAPDOOR, 1), 0); /* full */
    CHECK_EQ_INT(world_get(&s_w, 1, L + 6, 1), BLOCK_OAK_TRAPDOOR);
    world_set(&s_w, 1, L + 6, 1, BLOCK_AIR);
    /* Stairs that need a state: turned down, nothing left behind. */
    CHECK_EQ_INT(put(BLOCK_OAK_STAIRS, 3, L, 3, 0.0f, &x, &y, &z), 0);
    CHECK_EQ_INT(world_get(&s_w, 3, L + 1, 3), BLOCK_AIR);
    CHECK_EQ_INT(put(BLOCK_OAK_STAIRS, 5, L + 1, 5, 0.0f, &x, &y, &z), 0); /* into a flower's place */
    CHECK_EQ_INT(world_get(&s_w, 5, L + 1, 5), BLOCK_DANDELION);
    CHECK_EQ_INT(put(BLOCK_OAK_STAIRS, 3, L, 3, 3.0f * 1.5707963f, &x, &y, &z), 1); /* turn 0: no state */
    CHECK_EQ_INT(world_get(&s_w, 3, L + 1, 3), BLOCK_OAK_STAIRS);
    /* A second slab: no room for its mark, the slab stays as it was. */
    CHECK_EQ_INT(put(BLOCK_OAK_SLAB, 7, L + 1, 7, 0.0f, &x, &y, &z), 0);
    CHECK_EQ_INT(world_get(&s_w, 7, L + 1, 7), BLOCK_OAK_SLAB);
    CHECK_EQ_INT(world_shape_state(&s_w, 7, L + 1, 7), 0);
    /* A shut trapdoor that would need a state to open: stays shut. */
    {
        Player p = { 12.5f, (float)(L + 1), 12.5f, 0.0f, false };

        CHECK_EQ_INT(shape_toggle(&s_w, &p, 9, L + 1, 9), 0);
        CHECK_EQ_INT(world_get(&s_w, 9, L + 1, 9), BLOCK_OAK_TRAPDOOR);
        CHECK_EQ_INT(world_shape_state(&s_w, 9, L + 1, 9), 0);
        CHECK_EQ_INT(shape_toggle(&s_w, &p, 1, L + 5, 1), 1); /* one with a state opens */
        CHECK_EQ_INT(world_shape_state(&s_w, 1, L + 5, 1), 1 | SHAPE_OPEN);
    }
}

/* Bug 7: a lantern stands in water. */
static void fxs_lantern(void)
{
    WaterWrite out[WATER_SPREAD_MAX];
    int n, k, bad = 0;

    floor_world();
    world_set(&s_w, 0, L + 1, 0, BLOCK_WATER);
    world_set(&s_w, 1, L + 1, 0, BLOCK_LANTERN);
    n = water_rules_spread(&s_w, 0, L + 1, 0, BLOCK_WATER, out);
    CHECK_EQ_INT(n, 3); /* the other three sides */
    for (k = 0; k < n; k++)
        bad += out[k].x == 1 && out[k].y == L + 1 && out[k].z == 0;
    CHECK_EQ_INT(bad, 0);
    world_set(&s_w, 5, L + 1, 5, BLOCK_LANTERN); /* water over one: not down into it */
    world_set(&s_w, 5, L + 2, 5, BLOCK_WATER);
    n = water_rules_spread(&s_w, 5, L + 2, 5, BLOCK_WATER, out);
    for (k = bad = 0; k < n; k++)
        bad += out[k].y != L + 2;
    CHECK_EQ_INT(bad, 0);
    CHECK_EQ_INT(n, 4);
}

/* Lead's add: two panes (or fences) put down side by side join, the one
 * already there redrawn reaching the new one. *lo and *hi: how far along
 * x chunk 0's mesh draws cell (x, L + 1, 4). */
static void drawn_x(int x, float *lo, float *hi)
{
    const Chunk *nb[NB_COUNT];
    int n, i;

    world_neighbours(&s_w, 0, 0, nb);
    n = chunk_mesh_build(world_chunk(&s_w, 0, 0), nb, 0.0f, 0.0f, s_v, VERTS);
    *lo = 99.0f;
    *hi = -99.0f;
    for (i = 0; i + 2 < n; i += 3) {
        float mx = (s_v[i].x + s_v[i + 1].x + s_v[i + 2].x) / 3.0f;
        float my = (s_v[i].y + s_v[i + 1].y + s_v[i + 2].y) / 3.0f;

        if ((int)mx == x && my > L + 1.01f) {
            *lo = s_v[i].x < *lo ? s_v[i].x : *lo;
            *hi = s_v[i].x > *hi ? s_v[i].x : *hi;
        }
    }
}

static void fxs_links(void)
{
    static const int k_b[2] = { BLOCK_GLASS_PANE, BLOCK_OAK_FENCE };
    float lo, hi, post;
    int k, x, y, z;

    for (k = 0; k < 2; k++) {
        post = k_b[k] == BLOCK_GLASS_PANE ? 7.0f / 16.0f : 6.0f / 16.0f;
        test_world_cleared(&s_w);
        world_set(&s_w, 4, L, 4, BLOCK_STONE);
        world_set(&s_w, 5, L, 4, BLOCK_STONE);
        CHECK_EQ_INT(put(k_b[k], 4, L, 4, 0.0f, &x, &y, &z), 1); /* A, then B beside it */
        CHECK_EQ_INT(put(k_b[k], 5, L, 4, 0.0f, &x, &y, &z), 1);
        CHECK_EQ_INT(world_shape_links(&s_w, 4, L + 1, 4), 1 << FACE_POS_X);
        CHECK_EQ_INT(world_shape_links(&s_w, 5, L + 1, 4), 1 << FACE_NEG_X);
        drawn_x(4, &lo, &hi); /* A: its post to B, not its lone look */
        CHECK_NEAR(lo, 4.0f + post, TOL);
        CHECK_NEAR(hi, 5.0f, TOL);
        drawn_x(5, &lo, &hi); /* B: A's side to its post */
        CHECK_NEAR(lo, 5.0f, TOL);
        CHECK_NEAR(hi, 6.0f - post, TOL);
        { /* a body between the two posts meets the arms that join them */
            float blo[3] = { 4.9f, L + 1.2f, 4.45f }, bhi[3] = { 5.1f, L + 1.4f, 4.55f };

            CHECK_EQ_INT(body_box_hits(&s_w, blo, bhi, 0, 0, NULL), 1);
        }
    }
}

void test_fxs_shape(void)
{
    fxs_water_face();
    fxs_rest();
    fxs_aim();
    fxs_bodies();
    fxs_double_slab();
    fxs_full_table();
    fxs_lantern();
    fxs_links();
}
