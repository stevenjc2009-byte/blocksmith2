#include "block.h"
#include "block_door.h"
#include "place.h"
#include "player.h"
#include "raycast.h"
#include "shape.h"
#include "shape_world.h"
#include "test.h"
#include "world.h"

/* fxs-: what a rail, a plant, a door and a bed stand on, as in Minecraft:
 * a block whose whole top is there (a top slab, upside-down stairs, a shut
 * trapdoor in its cell's top), never a bottom slab, upright stairs, an
 * open trapdoor, a fence or a pane. A plant keeps to its own soil. A
 * trapdoor under one of them, or a trapdoor or a fence gate under a torch
 * or a lantern, does not swing open out from under it. */

#define L 20 /* the floor's top layer */

static World s_w;
static const Player k_away = { 10.5f, (float)(L + 1), 10.5f, 0.0f, false };

/* A stone floor, its top at L, under x and z -20 .. 19. */
static void floor_world(void)
{
    int x, z;

    test_world_cleared(&s_w);
    for (z = -20; z < 20; z++)
        for (x = -20; x < 20; x++)
            world_set(&s_w, x, L, z, BLOCK_STONE);
}

/* Support under the spot (x, L + 2, z): block in state at (x, L + 1, z). */
static void support(int x, int z, int block, int state)
{
    world_set_shape(&s_w, x, L + 1, z, block, state);
}

/* Put b down aimed at the top of (x, L + 1, z): did it go into the spot? */
static bool put_on(int b, int x, int z)
{
    RayHit hit = { x, L + 1, z, FACE_POS_Y, 1.0f };
    int px, py, pz;

    return place_block(&s_w, &k_away, &hit, b, &px, &py, &pz) && world_get(&s_w, x, L + 2, z) == b;
}

typedef struct {
    int block, state;
    bool full; /* is its top whole? */
} Under;

static const Under k_under[] = {
    { BLOCK_STONE_SLAB, 0, false },                         /* bottom slab */
    { BLOCK_STONE_SLAB, SHAPE_TOP, true },                  /* top slab */
    { BLOCK_PLANKS, SHAPE_DOUBLE, true },                   /* two slabs */
    { BLOCK_OAK_STAIRS, 0, false },                         /* upright stairs */
    { BLOCK_OAK_STAIRS, SHAPE_TOP, true },                  /* upside down */
    { BLOCK_OAK_TRAPDOOR, 0, false },                       /* shut, low */
    { BLOCK_OAK_TRAPDOOR, SHAPE_TOP, true },                /* shut, high */
    { BLOCK_OAK_TRAPDOOR, SHAPE_TOP | SHAPE_OPEN, false },  /* open */
    { BLOCK_OAK_FENCE, 0, false },
    { BLOCK_GLASS_PANE, 0, false },
    { BLOCK_STONE, 0, true },
};
#define UNDERS ((int)(sizeof k_under / sizeof k_under[0]))

/* A rail and a door each go on a whole top only; a flower and grass on
 * none of these (no soil). */
static void fxs_support_stands(void)
{
    static const int k_b[] = { BLOCK_RAIL, BLOCK_DANDELION, BLOCK_SHORT_GRASS, BLOCK_DOOR };
    int i, k;

    floor_world();
    for (k = 0; k < 4; k++)
        for (i = 0; i < UNDERS; i++) {
            int x = -18 + 3 * i, z = -18 + 4 * k;

            support(x, z, k_under[i].block, k_under[i].state);
            CHECK_EQ_INT(put_on(k_b[k], x, z), k_under[i].full && !block_is_plant(k_b[k]));
            if (k_b[k] == BLOCK_DOOR) /* its top half only with its bottom */
                CHECK_EQ_INT(world_get(&s_w, x, L + 3, z), k_under[i].full ? block_door_other(BLOCK_DOOR) : BLOCK_AIR);
        }
}

/* Minecraft's soil: grass, snowy grass, dirt, farmland for a sapling,
 * grass, a fern or a flower; for a dead bush sand, red sand, terracotta,
 * grass, snowy grass, dirt. Nothing else, and no shaped block. */
static void fxs_support_soil(void)
{
    static const int k_plant[] = { BLOCK_OAK_SAPLING, BLOCK_SHORT_GRASS, BLOCK_FERN, BLOCK_DANDELION,
                                   BLOCK_POPPY, BLOCK_OXEYE_DAISY, BLOCK_BLUE_ORCHID, BLOCK_DEAD_BUSH };
    static const int k_ground[] = { BLOCK_GRASS, BLOCK_SNOWY_GRASS, BLOCK_DIRT, BLOCK_FARMLAND,
                                    BLOCK_SAND, BLOCK_RED_SAND, BLOCK_TERRACOTTA, BLOCK_TERRACOTTA_BROWN,
                                    BLOCK_STONE, BLOCK_GRAVEL, BLOCK_COBBLESTONE, BLOCK_PLANKS, BLOCK_GLASS };
    /* one bit for each ground, in order: bushes, then the dead bush */
    static const unsigned k_bush = 0x00f, k_dead = 0x0f7;
    int i, k;

    floor_world();
    for (k = 0; k < 8; k++)
        for (i = 0; i < 13; i++) {
            int x = -18 + 3 * i, z = -18 + 4 * k;
            unsigned ok = k_plant[k] == BLOCK_DEAD_BUSH ? k_dead : k_bush;

            support(x, z, k_ground[i], 0);
            CHECK_EQ_INT(put_on(k_plant[k], x, z), (ok >> i) & 1);
        }
}

/* A sapling's own soil rule already turns down every shaped block. */
static void fxs_support_sapling(void)
{
    int i;

    floor_world();
    for (i = 0; i < UNDERS; i++) {
        int x = -18 + 3 * i;

        support(x, 0, k_under[i].block, k_under[i].state);
        CHECK_EQ_INT(put_on(BLOCK_OAK_SAPLING, x, 0), false);
    }
    support(0, 4, BLOCK_DIRT, 0);
    CHECK_EQ_INT(put_on(BLOCK_OAK_SAPLING, 0, 4), true);
}

/* A bed needs a whole top under both halves. */
static void fxs_support_bed(void)
{
    int f = block_bed_face(BLOCK_BED), dx = block_face_dx(f), dz = block_face_dz(f);
    int foot, head;

    for (foot = 0; foot < 2; foot++)
        for (head = 0; head < 2; head++) {
            floor_world();
            support(0, 0, BLOCK_STONE_SLAB, foot ? SHAPE_TOP : 0);
            support(dx, dz, BLOCK_STONE_SLAB, head ? SHAPE_TOP : 0);
            CHECK_EQ_INT(put_on(BLOCK_BED, 0, 0), foot && head);
            CHECK_EQ_INT(world_get(&s_w, dx, L + 2, dz), foot && head ? block_bed_other(BLOCK_BED) : BLOCK_AIR);
        }
}

/* The block under a rail, a plant or a door broken: it goes too. */
static void fxs_support_broken(void)
{
    static const int k_b[] = { BLOCK_RAIL, BLOCK_DANDELION, BLOCK_DOOR };
    int k;

    floor_world();
    for (k = 0; k < 3; k++) {
        int x = -10 + 4 * k;

        if (block_is_plant(k_b[k]))
            support(x, 0, BLOCK_GRASS, 0);
        else
            support(x, 0, BLOCK_STONE_SLAB, SHAPE_TOP);
        CHECK_EQ_INT(put_on(k_b[k], x, 0), true);
        CHECK_EQ_INT(world_break(&s_w, x, L + 1, 0), true);
        CHECK_EQ_INT(world_get(&s_w, x, L + 2, 0), BLOCK_AIR);
        CHECK_EQ_INT(world_get(&s_w, x, L + 3, 0), BLOCK_AIR);
    }
}

/* A shut high trapdoor under a rail, a plant (one an older world kept),
 * a door, a torch or a lantern stays shut: open, it would leave them on
 * nothing. With nothing on it, it opens. (A bed, like Minecraft's, keeps
 * its place when its floor goes.) */
static void fxs_support_trapdoor(void)
{
    static const int k_b[] = { BLOCK_RAIL, BLOCK_DANDELION, BLOCK_DOOR, BLOCK_AIR, BLOCK_TORCH, BLOCK_LANTERN };
    static const bool k_opens[] = { false, false, false, true, false, false };
    int k;

    floor_world();
    for (k = 0; k < 6; k++) {
        int x = -14 + 4 * k;

        support(x, 0, BLOCK_OAK_TRAPDOOR, SHAPE_TOP);
        if (block_is_plant(k_b[k]))
            world_set(&s_w, x, L + 2, 0, k_b[k]);
        else if (k_b[k] != BLOCK_AIR)
            CHECK_EQ_INT(put_on(k_b[k], x, 0), true);
        CHECK_EQ_INT(shape_toggle(&s_w, &k_away, x, L + 1, 0), k_opens[k]);
        CHECK_EQ_INT(world_shape_state(&s_w, x, L + 1, 0), SHAPE_TOP | (k_opens[k] ? SHAPE_OPEN : 0));
        CHECK_EQ_INT(world_get(&s_w, x, L + 2, 0), k_b[k]);
    }
    /* under a rail an older world kept: an open one shuts, then stays shut */
    support(10, 0, BLOCK_OAK_TRAPDOOR, SHAPE_TOP | SHAPE_OPEN);
    world_set(&s_w, 10, L + 2, 0, BLOCK_RAIL);
    CHECK_EQ_INT(shape_toggle(&s_w, &k_away, 10, L + 1, 0), true);
    CHECK_EQ_INT(shape_toggle(&s_w, &k_away, 10, L + 1, 0), false);
    CHECK_EQ_INT(world_shape_state(&s_w, 10, L + 1, 0), SHAPE_TOP);
    /* a low one, whole neither shut nor open, still swings both ways */
    support(14, 0, BLOCK_OAK_TRAPDOOR, 0);
    world_set(&s_w, 14, L + 2, 0, BLOCK_RAIL);
    CHECK_EQ_INT(shape_toggle(&s_w, &k_away, 14, L + 1, 0), true);
    CHECK_EQ_INT(shape_toggle(&s_w, &k_away, 14, L + 1, 0), true);
    CHECK_EQ_INT(world_shape_state(&s_w, 14, L + 1, 0), 0);
    /* a torch or a lantern on a low one: it stays shut; an open one shuts */
    for (k = 0; k < 2; k++) {
        support(-14 + 4 * k, 4, BLOCK_OAK_TRAPDOOR, 0);
        CHECK_EQ_INT(put_on(k ? BLOCK_LANTERN : BLOCK_TORCH, -14 + 4 * k, 4), true);
        CHECK_EQ_INT(shape_toggle(&s_w, &k_away, -14 + 4 * k, L + 1, 4), false);
        CHECK_EQ_INT(world_shape_state(&s_w, -14 + 4 * k, L + 1, 4), 0);
        support(-6 + 4 * k, 4, BLOCK_OAK_TRAPDOOR, SHAPE_OPEN);
        world_set(&s_w, -6 + 4 * k, L + 2, 4, k ? BLOCK_LANTERN : BLOCK_TORCH);
        CHECK_EQ_INT(shape_toggle(&s_w, &k_away, -6 + 4 * k, L + 1, 4), true);
        CHECK_EQ_INT(world_shape_state(&s_w, -6 + 4 * k, L + 1, 4), 0);
    }
    /* the same on a fence gate: shut, it stays shut; open, it shuts */
    for (k = 0; k < 2; k++) {
        support(2 + 4 * k, 4, BLOCK_OAK_FENCE_GATE, 0);
        CHECK_EQ_INT(put_on(k ? BLOCK_LANTERN : BLOCK_TORCH, 2 + 4 * k, 4), true);
        CHECK_EQ_INT(shape_toggle(&s_w, &k_away, 2 + 4 * k, L + 1, 4), false);
        CHECK_EQ_INT(world_shape_state(&s_w, 2 + 4 * k, L + 1, 4), 0);
        support(2 + 4 * k, 8, BLOCK_OAK_FENCE_GATE, SHAPE_OPEN);
        world_set(&s_w, 2 + 4 * k, L + 2, 8, k ? BLOCK_LANTERN : BLOCK_TORCH);
        CHECK_EQ_INT(shape_toggle(&s_w, &k_away, 2 + 4 * k, L + 1, 8), true);
        CHECK_EQ_INT(world_shape_state(&s_w, 2 + 4 * k, L + 1, 8), 0);
    }
    support(14, 8, BLOCK_OAK_FENCE_GATE, 0); /* with nothing on it, it opens */
    CHECK_EQ_INT(shape_toggle(&s_w, &k_away, 14, L + 1, 8), true);
    CHECK_EQ_INT(world_shape_state(&s_w, 14, L + 1, 8), SHAPE_OPEN);
}

void test_fxs_support(void)
{
    fxs_support_stands();
    fxs_support_soil();
    fxs_support_sapling();
    fxs_support_bed();
    fxs_support_broken();
    fxs_support_trapdoor();
}
