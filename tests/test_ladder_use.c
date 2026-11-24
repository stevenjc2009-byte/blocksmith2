#include <math.h>
#include <stdlib.h>

#include "block.h"
#include "dropped.h"
#include "gamemode.h"
#include "item.h"
#include "place.h"
#include "player.h"
#include "test.h"
#include "tool.h"
#include "use.h"
#include "world.h"

/* Row 5-10: the ladder in use. Placed against the side of a solid block,
 * facing out of it; it falls when its wall breaks, dropping itself in a
 * survival world; the player climbs it by walking into its wall. Its
 * block, picture, recipe and mesh: test_ladder.c. */

#define L 64           /* the height the scenes stand at */
#define DT (1.0f / 30.0f)
#define WALK 4.3f      /* walking speed, blocks a second */

static World s_w;
static const GameRules k_survival = { GAMEMODE_SURVIVAL, DEATH_NORMAL };
static const GameRules k_creative = { GAMEMODE_CREATIVE, DEATH_NORMAL };
static const int k_sides[4] = { FACE_POS_X, FACE_NEG_X, FACE_POS_Z, FACE_NEG_Z };

static RayHit ladder_hit(int x, int y, int z, int face)
{
    RayHit h = { x, y, z, face, 1.0f };

    return h;
}

static int ladder_put(const Player *p, int x, int y, int z, int face, int b)
{
    RayHit h = ladder_hit(x, y, z, face);
    int px, py, pz;

    return place_block(&s_w, p, &h, b, &px, &py, &pz);
}

/* Placed against a side, facing out of it; never on a top or a bottom, a
 * wall that is not solid, or into water; it may go where the player is. */
static void ladder_place(void)
{
    Player far = { 30.5f, (float)L, 30.5f, 0.0f, true };
    Player in = { 1.5f, (float)L, 4.5f, 0.0f, true };
    int i;

    test_world_cleared(&s_w);
    world_set(&s_w, 0, L, 0, BLOCK_STONE);
    for (i = 0; i < 4; i++) {
        int f = k_sides[i];

        CHECK_EQ_INT(ladder_put(&far, 0, L, 0, f, BLOCK_LADDER), 1);
        CHECK_EQ_INT(world_get(&s_w, block_face_dx(f), L, block_face_dz(f)), block_ladder_facing(f));
    }
    CHECK_EQ_INT(ladder_put(&far, 0, L, 0, FACE_POS_Y, BLOCK_LADDER), 0);
    CHECK_EQ_INT(ladder_put(&far, 0, L, 0, FACE_NEG_Y, BLOCK_LADDER), 0);
    CHECK_EQ_INT(world_get(&s_w, 0, L + 1, 0) + world_get(&s_w, 0, L - 1, 0), BLOCK_AIR);
    /* Not on a top or a bottom even with a wall on every side of the cell;
     * the instrument: the same cell from a side takes one. */
    world_set(&s_w, 11, L, 11, BLOCK_STONE);
    world_set(&s_w, 11, L + 4, 11, BLOCK_STONE);
    for (i = 0; i < 4; i++) {
        world_set(&s_w, 11 + block_face_dx(k_sides[i]), L + 1, 11 + block_face_dz(k_sides[i]), BLOCK_STONE);
        world_set(&s_w, 11 + block_face_dx(k_sides[i]), L + 3, 11 + block_face_dz(k_sides[i]), BLOCK_STONE);
    }
    CHECK_EQ_INT(ladder_put(&far, 11, L, 11, FACE_POS_Y, BLOCK_LADDER), 0);
    CHECK_EQ_INT(ladder_put(&far, 11, L + 4, 11, FACE_NEG_Y, BLOCK_LADDER), 0);
    CHECK_EQ_INT(world_get(&s_w, 11, L + 1, 11) + world_get(&s_w, 11, L + 3, 11), BLOCK_AIR);
    CHECK_EQ_INT(ladder_put(&far, 10, L + 1, 11, FACE_POS_X, BLOCK_LADDER), 1);
    CHECK_EQ_INT(world_get(&s_w, 11, L + 1, 11), BLOCK_LADDER);
    /* A turned id is put down facing the hit side all the same. */
    world_set(&s_w, 0, L, 2, BLOCK_GLASS); /* glass is solid: a wall */
    CHECK_EQ_INT(ladder_put(&far, 0, L, 2, FACE_POS_X, BLOCK_LADDER_NORTH), 1);
    CHECK_EQ_INT(world_get(&s_w, 1, L, 2), BLOCK_LADDER);
    /* No solid wall behind: aimed at air, at a torch or at a ladder. */
    world_set(&s_w, 6, L, 6, BLOCK_TORCH);
    CHECK_EQ_INT(ladder_put(&far, 8, L, 8, FACE_POS_X, BLOCK_LADDER), 0);
    CHECK_EQ_INT(ladder_put(&far, 6, L, 6, FACE_POS_X, BLOCK_LADDER), 0);
    CHECK_EQ_INT(ladder_put(&far, 1, L, 0, FACE_POS_Z, BLOCK_LADDER), 0);
    CHECK_EQ_INT(world_get(&s_w, 9, L, 8) + world_get(&s_w, 7, L, 6) + world_get(&s_w, 1, L, 1), BLOCK_AIR);
    /* Not into water. */
    world_set(&s_w, 0, L, -4, BLOCK_STONE);
    world_set(&s_w, 1, L, -4, BLOCK_WATER);
    CHECK_EQ_INT(ladder_put(&far, 0, L, -4, FACE_POS_X, BLOCK_LADDER), 0);
    CHECK_EQ_INT(world_get(&s_w, 1, L, -4), BLOCK_WATER);
    /* Where the player stands, which a block may not. */
    world_set(&s_w, 0, L, 4, BLOCK_STONE);
    CHECK_EQ_INT(ladder_put(&in, 0, L, 4, FACE_POS_X, BLOCK_DIRT), 0);
    CHECK_EQ_INT(ladder_put(&in, 0, L, 4, FACE_POS_X, BLOCK_LADDER), 1);
    CHECK_EQ_INT(world_get(&s_w, 1, L, 4), BLOCK_LADDER);
    /* In a plant's place. */
    world_set(&s_w, 0, L, 6, BLOCK_STONE);
    world_set(&s_w, 1, L, 6, BLOCK_POPPY);
    CHECK_EQ_INT(ladder_put(&far, 0, L, 6, FACE_POS_X, BLOCK_LADDER), 1);
    CHECK_EQ_INT(world_get(&s_w, 1, L, 6), BLOCK_LADDER);
}

/* Breaking a wall takes the ladders hung on it, and no others. */
static void ladder_falls(void)
{
    Player far = { 30.5f, (float)L, 30.5f, 0.0f, true };
    int i;

    test_world_cleared(&s_w);
    world_set(&s_w, 0, L, 0, BLOCK_STONE);
    for (i = 0; i < 4; i++)
        ladder_put(&far, 0, L, 0, k_sides[i], BLOCK_LADDER);
    CHECK_EQ_INT(world_hung(&s_w, 0, L, 0), (1 << FACE_POS_X) | (1 << FACE_NEG_X) | (1 << FACE_POS_Z) | (1 << FACE_NEG_Z));
    /* A ladder beside a block but hung on the next one over is not its. */
    world_set(&s_w, 10, L, 10, BLOCK_STONE);
    world_set(&s_w, 12, L, 10, BLOCK_STONE);
    CHECK_EQ_INT(ladder_put(&far, 12, L, 10, FACE_NEG_X, BLOCK_LADDER), 1);
    CHECK_EQ_INT(world_hung(&s_w, 10, L, 10), 0);
    CHECK_EQ_INT(world_hung(&s_w, 12, L, 10), 1 << FACE_NEG_X);
    CHECK_EQ_INT(world_hung(&s_w, 0, L + 1, 0), 0);

    CHECK_EQ_INT(world_break(&s_w, 0, L, 0), 1);
    for (i = 0; i < 4; i++)
        CHECK_EQ_INT(world_get(&s_w, block_face_dx(k_sides[i]), L, block_face_dz(k_sides[i])), BLOCK_AIR);
    CHECK_EQ_INT(world_break(&s_w, 10, L, 10), 1);
    CHECK_EQ_INT(world_get(&s_w, 11, L, 10), BLOCK_LADDER_WEST);
    CHECK_EQ_INT(world_break(&s_w, 11, L, 10), 1); /* the ladder itself: its wall stays */
    CHECK_EQ_INT(world_get(&s_w, 11, L, 10), BLOCK_AIR);
    CHECK_EQ_INT(world_get(&s_w, 12, L, 10), BLOCK_STONE);
}

/* Survival: each fallen ladder drops one from its own cell. */
static void ladder_drops(void)
{
    Dropped d;
    int k, n = 0, east = 0;

    dropped_init(&d);
    CHECK_EQ_INT(use_hung(&d, &k_creative, 0, L, 0, 1 << FACE_POS_X), 0);
    CHECK_EQ_INT(use_hung(&d, &k_survival, 0, L, 0, 0), 0);
    CHECK_EQ_INT(use_hung(&d, &k_survival, 0, L, 0, (1 << FACE_POS_X) | (1 << FACE_NEG_Z)), 2);
    for (k = 0; k < DROPPED_MAX; k++)
        if (d.d[k].live) {
            n += d.d[k].id == BLOCK_LADDER ? d.d[k].count : 100;
            east += fabsf(d.d[k].x - 1.5f) < 1e-4f && fabsf(d.d[k].z - 0.5f) < 1e-4f;
            east += 10 * (fabsf(d.d[k].x - 0.5f) < 1e-4f && fabsf(d.d[k].z + 0.5f) < 1e-4f);
        }
    CHECK_EQ_INT(n, 2);
    CHECK_EQ_INT(east, 11);
    dropped_init(&d); /* a ladder broken by hand drops the first id */
    CHECK_EQ_INT(use_broke(&d, &k_survival, 5u, 0, L, 0, BLOCK_LADDER_NORTH, BLOCK_AIR, BLOCK_AIR), 1);
    for (k = 0, n = 0; k < DROPPED_MAX; k++)
        n += d.d[k].live && d.d[k].id == BLOCK_LADDER;
    CHECK_EQ_INT(n, 1);
}

static void ladder_run(Player *p, float vx, float vz, int frames, float *top, float *low_vy)
{
    int i;

    for (i = 0; i < frames; i++) {
        player_step(p, &s_w, vx, vz, DT);
        if (top && p->y > *top)
            *top = p->y;
        if (low_vy && p->vy < *low_vy)
            *low_vy = p->vy;
    }
}

/* A floor, a wall 5 high (x -5..0) and ladders up its +x side at x 1. */
static void ladder_tower(void)
{
    int x, y, z;

    test_world_cleared(&s_w);
    for (z = -8; z <= 8; z++)
        for (x = -8; x <= 8; x++) {
            world_set(&s_w, x, L - 1, z, BLOCK_STONE);
            for (y = L; y < L + 5; y++)
                if (x >= -5 && x <= 0 && z >= -1 && z <= 1)
                    world_set(&s_w, x, y, z, BLOCK_STONE);
        }
    for (y = L; y < L + 5; y++)
        world_set(&s_w, 1, y, 0, BLOCK_LADDER);
}

/* Walking into the wall climbs at 2.35 a second, up and onto the top;
 * otherwise it slides down at 3 a second at most. */
static void ladder_climb(void)
{
    Player p = { 1.5f, (float)L, 0.5f, 0.0f, true };
    float top = 0.0f, low = 0.0f, y0;
    int i;

    ladder_tower();
    CHECK_EQ_INT(player_on_ladder(&s_w, &p), 1);
    for (i = 0; i < 30 && p.y < L + 0.5f; i++)
        ladder_run(&p, -WALK, 0.0f, 1, NULL, NULL);
    CHECK_EQ_INT(p.y >= L + 0.5f && p.y < L + 0.7f, 1);
    y0 = p.y;
    ladder_run(&p, -WALK, 0.0f, 15, NULL, NULL);
    CHECK_NEAR(p.y - y0, PLAYER_CLIMB_SPEED * 0.5f, 0.01f);
    CHECK_NEAR(p.x, 1.0f + PLAYER_HALF, 1e-3f); /* against the wall all the way */
    ladder_run(&p, -WALK, 0.0f, 60, NULL, NULL); /* on up, and over onto the top */
    CHECK_NEAR(p.y, (float)(L + 5), 1e-3f);
    CHECK_EQ_INT(p.on_ground && p.x < 0.0f, 1);
    CHECK_EQ_INT(player_on_ladder(&s_w, &p), 0);

    /* Walking away from the wall: no climb. */
    p.x = 1.5f, p.y = (float)L, p.z = 0.5f, p.vy = 0.0f;
    top = p.y;
    ladder_run(&p, WALK, 0.0f, 6, &top, NULL);
    CHECK_NEAR(top, (float)L, 1e-4f);

    /* Let go high up: slides, no faster than 3 a second, to the floor. */
    p.x = 1.5f, p.y = L + 4.2f, p.z = 0.5f, p.vy = 0.0f;
    ladder_run(&p, 0.0f, 0.0f, 15, NULL, &low);
    CHECK_NEAR(low, -PLAYER_LADDER_SLIDE, 1e-4f);
    CHECK_NEAR(p.y, L + 4.2f - 1.5f + 0.1f, 0.12f); /* ~0.1 s to reach 3 a second */
    ladder_run(&p, 0.0f, 0.0f, 45, NULL, &low);
    CHECK_NEAR(low, -PLAYER_LADDER_SLIDE, 1e-4f);
    CHECK_EQ_INT(p.on_ground && fabsf(p.y - (float)L) < 1e-4f, 1);
    /* The instrument: the same drop beside the ladder falls faster. */
    p.x = 3.5f, p.y = L + 4.2f, p.z = 0.5f, p.vy = 0.0f, low = 0.0f;
    ladder_run(&p, 0.0f, 0.0f, 12, NULL, &low);
    CHECK_EQ_INT(low < -2.0f * PLAYER_LADDER_SLIDE, 1);

    p.y = -5.0f;
    CHECK_EQ_INT(player_on_ladder(&s_w, &p), 0);
    p.y = (float)(WORLD_HEIGHT + 3);
    CHECK_EQ_INT(player_on_ladder(&s_w, &p), 0);
}

/* A ladder hung at head height (its bottom one up, on a wall two high,
 * the cell at the feet air) is climbed too, and over onto the top: there
 * is no jump button to get the feet onto it, and the wall is too high to
 * hop (found on Azahar, row 5-10b). One higher than the head is not. */
static void ladder_head_high(void)
{
    Player p = { 1.5f, (float)L, 0.5f, 0.0f, true };
    float top;
    int x, y, z;

    test_world_cleared(&s_w);
    for (z = -8; z <= 8; z++)
        for (x = -8; x <= 8; x++) {
            world_set(&s_w, x, L - 1, z, BLOCK_STONE);
            for (y = L; y < L + 2; y++)
                if (x >= -5 && x <= 0 && z >= -1 && z <= 1)
                    world_set(&s_w, x, y, z, BLOCK_STONE);
        }
    world_set(&s_w, 1, L + 1, 0, BLOCK_LADDER);
    CHECK_EQ_INT(player_on_ladder(&s_w, &p), 1);
    top = p.y;
    ladder_run(&p, -WALK, 0.0f, 45, &top, NULL);
    CHECK_NEAR(p.y, (float)(L + 2), 1e-3f);
    CHECK_EQ_INT(p.on_ground && p.x < 0.0f, 1);
    CHECK_EQ_INT(player_on_ladder(&s_w, &p), 0);
    /* The instrument: with no ladder the same walk stays on the floor. */
    world_set(&s_w, 1, L + 1, 0, BLOCK_AIR);
    p.x = 1.5f, p.y = (float)L, p.z = 0.5f, p.vy = 0.0f;
    top = p.y;
    ladder_run(&p, -WALK, 0.0f, 45, &top, NULL);
    CHECK_NEAR(top, (float)L, 1e-4f);
    /* Two up, above the head: out of reach. */
    world_set(&s_w, 1, L + 2, 0, BLOCK_LADDER);
    p.x = 1.5f, p.y = (float)L, p.z = 0.5f, p.vy = 0.0f;
    CHECK_EQ_INT(player_on_ladder(&s_w, &p), 0);
    /* One below the feet: not on it. The instrument: the feet in it, on. */
    p.y = (float)(L + 3);
    CHECK_EQ_INT(player_on_ladder(&s_w, &p), 0);
    p.y = (float)(L + 2);
    CHECK_EQ_INT(player_on_ladder(&s_w, &p), 1);
}

void test_ladder_use(void)
{
    ladder_place();
    ladder_falls();
    ladder_drops();
    ladder_climb();
    ladder_head_high();
}
