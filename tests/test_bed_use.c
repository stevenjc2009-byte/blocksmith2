#include <math.h>
#include <stdlib.h>

#include "block.h"
#include "dropped.h"
#include "gamemode.h"
#include "item.h"
#include "place.h"
#include "player.h"
#include "test.h"
#include "use.h"
#include "world.h"

/* Row 5-10: the bed in use. Put down as its foot where aimed, its head one
 * step on away from the player, both on solid ground, the head's cell
 * clear (a plant gives way), neither where the player is; breaking either
 * half takes both, and drops one bed; nothing holds it up; the player
 * cannot walk into it. Its ids, picture, mesh and recipe: test_bed.c. */

#define L 64           /* the height the scenes stand at */
#define DT (1.0f / 30.0f)
#define WALK 4.3f      /* walking speed, blocks a second */

static World s_w;
static const GameRules k_survival = { GAMEMODE_SURVIVAL, DEATH_NORMAL };
/* Where the head goes from the foot, by k: away from the player, the
 * chest's front (+x, +z, -x, -z for k 0 to 3) being toward them. */
static const int k_head[4][2] = { { -1, 0 }, { 0, -1 }, { 1, 0 }, { 0, 1 } };

/* Put b down aimed at the top of (x, y - 1, z): into (x, y, z). */
static int bed_put(const Player *p, int x, int y, int z, int b)
{
    RayHit h = { x, y - 1, z, FACE_POS_Y, 1.0f };
    int px, py, pz;

    return place_block(&s_w, p, &h, b, &px, &py, &pz);
}

static void bed_floor(int x0, int x1, int z0, int z1)
{
    int x, z;

    test_world_cleared(&s_w);
    for (z = z0; z <= z1; z++)
        for (x = x0; x <= x1; x++)
            world_set(&s_w, x, L - 1, z, BLOCK_STONE);
}

static void bed_place(void)
{
    Player far = { 0.5f, (float)L, 30.5f, 0.0f, true };
    int k, n = 0;

    bed_floor(-4, 31, -4, 16);
    /* Both halves, facing as turned, the head away from the player. */
    for (k = 0; k < 4; k++) {
        CHECK_EQ_INT(bed_put(&far, 4 * k, L, 0, BLOCK_BED + k), 1);
        CHECK_EQ_INT(world_get(&s_w, 4 * k, L, 0), BLOCK_BED + k);
        CHECK_EQ_INT(world_get(&s_w, 4 * k + k_head[k][0], L, k_head[k][1]), BLOCK_BED + 4 + k);
    }
    for (k = -4; k < 16; k++) /* nothing else */
        n += world_get(&s_w, k, L, -1) != BLOCK_AIR || world_get(&s_w, k, L, 1) != BLOCK_AIR ||
             world_get(&s_w, k, L + 1, 0) != BLOCK_AIR;
    CHECK_EQ_INT(n, 2); /* k 1's head at z -1, k 3's at z 1 */
    /* Any bed id goes down as its foot, the way it faces. */
    CHECK_EQ_INT(bed_put(&far, 20, L, 0, BLOCK_BED + 4 + 3), 1);
    CHECK_EQ_INT(world_get(&s_w, 20, L, 0) * 1000 + world_get(&s_w, 20, L, 1), (BLOCK_BED + 3) * 1000 + BLOCK_BED + 7);

    /* Not into water; not with the head's cell taken; a plant gives way. */
    world_set(&s_w, 0, L, 6, BLOCK_WATER);
    CHECK_EQ_INT(bed_put(&far, 0, L, 6, BLOCK_BED + 2), 0);
    CHECK_EQ_INT(world_get(&s_w, 0, L, 6) * 1000 + world_get(&s_w, 1, L, 6), BLOCK_WATER * 1000);
    world_set(&s_w, 5, L, 6, BLOCK_STONE);
    CHECK_EQ_INT(bed_put(&far, 4, L, 6, BLOCK_BED + 2), 0);
    CHECK_EQ_INT(world_get(&s_w, 4, L, 6), BLOCK_AIR);
    world_set(&s_w, 9, L, 6, BLOCK_TORCH);
    CHECK_EQ_INT(bed_put(&far, 8, L, 6, BLOCK_BED + 2), 0);
    CHECK_EQ_INT(world_get(&s_w, 8, L, 6) * 1000 + world_get(&s_w, 9, L, 6), BLOCK_TORCH);
    world_set(&s_w, 13, L, 6, BLOCK_POPPY);
    CHECK_EQ_INT(bed_put(&far, 12, L, 6, BLOCK_BED + 2), 1);
    CHECK_EQ_INT(world_get(&s_w, 13, L, 6), BLOCK_BED + 6);
    /* Both halves on solid ground: not over air or a torch, either half. */
    world_set(&s_w, 17, L - 1, 6, BLOCK_AIR);
    CHECK_EQ_INT(bed_put(&far, 16, L, 6, BLOCK_BED + 2), 0);
    world_set(&s_w, 20, L - 1, 6, BLOCK_TORCH);
    CHECK_EQ_INT(bed_put(&far, 20, L, 6, BLOCK_BED + 2), 0);
    world_set(&s_w, 25, L - 1, 6, BLOCK_GLASS); /* glass is solid */
    CHECK_EQ_INT(bed_put(&far, 24, L, 6, BLOCK_BED + 2), 1);
    n = 0;
    for (k = 16; k < 22; k++)
        n += world_get(&s_w, k, L, 6) != BLOCK_AIR;
    CHECK_EQ_INT(n, 0);
    {   /* aimed at a block's side, nothing under the foot's cell */
        RayHit h = { 26, L + 2, 10, FACE_POS_X, 1.0f };
        int px, py, pz;

        world_set(&s_w, 26, L + 2, 10, BLOCK_STONE);
        world_set(&s_w, 28, L + 1, 10, BLOCK_STONE); /* the head's has ground */
        CHECK_EQ_INT(place_block(&s_w, &far, &h, BLOCK_BED + 2, &px, &py, &pz), 0);
        CHECK_EQ_INT(world_get(&s_w, 27, L + 2, 10) + world_get(&s_w, 28, L + 2, 10), BLOCK_AIR);
    }
    /* The head's cell past the world's loaded chunks (x 31 is the last). */
    CHECK_EQ_INT(bed_put(&far, 31, L, 6, BLOCK_BED + 2), 0);
    CHECK_EQ_INT(world_get(&s_w, 31, L, 6), BLOCK_AIR);
    CHECK_EQ_INT(bed_put(&far, 31, L, 6, BLOCK_BED), 1); /* the instrument: the head the other way */
}

/* Not where the player is, in either cell. */
static void bed_player(void)
{
    Player far = { 0.5f, (float)L, 30.5f, 0.0f, true };
    Player foot = { 2.5f, (float)L, 10.5f, 0.0f, true };
    Player head = { 3.5f, (float)L, 10.5f, 0.0f, true };
    Player over = { 3.5f, (float)L - 1.5f, 10.5f, 0.0f, false }; /* only the head in the cell */

    bed_floor(-4, 12, 8, 12);
    CHECK_EQ_INT(bed_put(&foot, 2, L, 10, BLOCK_BED + 2), 0);
    CHECK_EQ_INT(bed_put(&head, 2, L, 10, BLOCK_BED + 2), 0);
    CHECK_EQ_INT(bed_put(&over, 2, L, 10, BLOCK_BED + 2), 0);
    CHECK_EQ_INT(world_get(&s_w, 2, L, 10) + world_get(&s_w, 3, L, 10), BLOCK_AIR);
    CHECK_EQ_INT(bed_put(&far, 2, L, 10, BLOCK_BED + 2), 1); /* the instrument: the spot itself is fine */
}

/* Breaking either half takes both; what it lies on does not; another
 * bed's half beside it stays. */
static void bed_break(void)
{
    Player far = { 0.5f, (float)L, 30.5f, 0.0f, true };

    bed_floor(-4, 24, -4, 4);
    CHECK_EQ_INT(bed_put(&far, 0, L, 0, BLOCK_BED + 2), 1);
    CHECK_EQ_INT(bed_put(&far, 4, L, 0, BLOCK_BED + 3), 1);
    CHECK_EQ_INT(bed_put(&far, 8, L, 0, BLOCK_BED + 2), 1);
    CHECK_EQ_INT(world_break(&s_w, 0, L, 0), 1); /* the foot */
    CHECK_EQ_INT(world_get(&s_w, 0, L, 0) + world_get(&s_w, 1, L, 0), BLOCK_AIR);
    CHECK_EQ_INT(world_break(&s_w, 4, L, 1), 1); /* the head */
    CHECK_EQ_INT(world_get(&s_w, 4, L, 0) + world_get(&s_w, 4, L, 1), BLOCK_AIR);
    CHECK_EQ_INT(world_break(&s_w, 8, L - 1, 0), 1);
    CHECK_EQ_INT(world_break(&s_w, 9, L - 1, 0), 1);
    CHECK_EQ_INT(world_get(&s_w, 8, L, 0) * 1000 + world_get(&s_w, 9, L, 0), (BLOCK_BED + 2) * 1000 + BLOCK_BED + 6);
    /* A foot whose head is not its own: the other one stays. */
    world_set(&s_w, 12, L, 0, BLOCK_BED + 2);
    world_set(&s_w, 13, L, 0, BLOCK_BED + 4);
    CHECK_EQ_INT(world_break(&s_w, 12, L, 0), 1);
    CHECK_EQ_INT(world_get(&s_w, 13, L, 0), BLOCK_BED + 4);
    world_set(&s_w, 16, L, 0, BLOCK_BED + 6);
    world_set(&s_w, 15, L, 0, BLOCK_DOOR + 2);
    CHECK_EQ_INT(world_break(&s_w, 16, L, 0), 1);
    CHECK_EQ_INT(world_get(&s_w, 15, L, 0), BLOCK_DOOR + 2);
}

/* Survival: either half drops one bed, from its own cell. */
static void bed_drops(void)
{
    Dropped d;
    int k, beds = 0, other = 0;

    dropped_init(&d);
    CHECK_EQ_INT(use_broke(&d, &k_survival, 5u, 0, L, 0, BLOCK_BED + 3, BLOCK_AIR, BLOCK_AIR), 1);
    CHECK_EQ_INT(use_broke(&d, &k_survival, 5u, 4, L, 0, BLOCK_BED + 6, BLOCK_AIR, ITEM_WOOD_AXE), 1);
    for (k = 0; k < DROPPED_MAX; k++)
        if (d.d[k].live) {
            beds += d.d[k].id == BLOCK_BED ? d.d[k].count : 0;
            other += d.d[k].id != BLOCK_BED;
        }
    CHECK_EQ_INT(beds, 2);
    CHECK_EQ_INT(other, 0);
}

/* A floor and a bed lying across the way at x 3 and 4; walk +x from x 0.5
 * for two seconds; *top: the highest the feet went. */
static float bed_walk_to(bool roof, float *top)
{
    Player p = { 0.5f, (float)L, 0.5f, 0.0f, true };
    int i;

    bed_floor(-3, 12, -3, 3);
    world_set(&s_w, 3, L, 0, BLOCK_BED + 2);
    world_set(&s_w, 4, L, 0, BLOCK_BED + 6);
    if (roof) { /* no room to stand on it */
        world_set(&s_w, 3, L + 2, 0, BLOCK_STONE);
        world_set(&s_w, 4, L + 2, 0, BLOCK_STONE);
    }
    *top = p.y;
    for (i = 0; i < 60; i++) {
        player_step(&p, &s_w, WALK, 0.0f, DT);
        *top = p.y > *top ? p.y : *top;
    }
    return p.x;
}

/* The whole cell stops the player, as a block would: it hops up onto it
 * where there is room, and is stopped where there is not. */
static void bed_walk(void)
{
    float top;
    int b, bad = 0;

    test_world_cleared(&s_w);
    for (b = BLOCK_BED; b <= BLOCK_BED_END; b++) {
        world_set(&s_w, 0, L, 0, b);
        bad += !player_solid(&s_w, 0, L, 0);
    }
    world_set(&s_w, 0, L, 0, BLOCK_POPPY); /* the instrument: a plant does not */
    CHECK_EQ_INT(player_solid(&s_w, 0, L, 0), 0);
    CHECK_EQ_INT(bad, 0);
    CHECK_NEAR(bed_walk_to(true, &top), 3.0f - PLAYER_HALF, 1e-3f);
    CHECK_EQ_INT(bed_walk_to(false, &top) > 6.0f, 1);
    CHECK_EQ_INT(top >= (float)L + 1.0f, 1);
}

void test_bed_use(void)
{
    bed_place();
    bed_player();
    bed_break();
    bed_drops();
    bed_walk();
}
