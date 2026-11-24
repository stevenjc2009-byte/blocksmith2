#include <math.h>
#include <stdlib.h>

#include "block.h"
#include "door.h"
#include "dropped.h"
#include "gamemode.h"
#include "item.h"
#include "place.h"
#include "player.h"
#include "test.h"
#include "use.h"
#include "world.h"

/* Row 5-10: the door in use. Put down on solid ground, both halves at
 * once, shut, turned to the player; breaking either half, or the block it
 * stands on, takes both; L swings both halves open or shut, but never
 * shut on the player; a shut door stops the player, an open one does not.
 * Its ids, picture, mesh and recipe: test_door.c. */

#define L 64           /* the height the scenes stand at */
#define DT (1.0f / 30.0f)
#define WALK 4.3f      /* walking speed, blocks a second */

static World s_w;
static const GameRules k_survival = { GAMEMODE_SURVIVAL, DEATH_NORMAL };

/* Put b down aimed at the top of (x, y - 1, z): into (x, y, z). */
static int door_put(const Player *p, int x, int y, int z, int b)
{
    RayHit h = { x, y - 1, z, FACE_POS_Y, 1.0f };
    int px, py, pz;

    return place_block(&s_w, p, &h, b, &px, &py, &pz);
}

static int door_pair(int x, int y, int z) /* lower and upper ids, 1000 * lower + upper */
{
    return 1000 * world_get(&s_w, x, y, z) + world_get(&s_w, x, y + 1, z);
}

static void door_place(void)
{
    Player far = { 30.5f, (float)L, 30.5f, 0.0f, true };
    Player low = { 16.5f, (float)L - 1.5f, 8.5f, 0.0f, false };  /* the head in (16, L, 8) only */
    Player high = { 18.5f, (float)L + 1.5f, 8.5f, 0.0f, false }; /* the feet in (18, L + 1, 8) only */
    int k, x;

    test_world_cleared(&s_w);
    for (x = -2; x < 24; x++)
        world_set(&s_w, x, L - 1, 0, BLOCK_STONE);
    /* Both halves, shut, facing as turned. */
    for (k = 0; k < 4; k++) {
        CHECK_EQ_INT(door_put(&far, 2 * k, L, 0, BLOCK_DOOR + k), 1);
        CHECK_EQ_INT(door_pair(2 * k, L, 0), 1000 * (BLOCK_DOOR + k) + BLOCK_DOOR + 8 + k);
    }
    /* Any door id goes down as its shut lower half, the way it faces. */
    CHECK_EQ_INT(door_put(&far, 10, L, 0, BLOCK_DOOR + 8 + 4 + 3), 1);
    CHECK_EQ_INT(door_pair(10, L, 0), 1000 * (BLOCK_DOOR + 3) + BLOCK_DOOR + 11);

    /* Not on anything that is not solid: air, a torch, a door. */
    world_set(&s_w, 0, L - 1, 8, BLOCK_AIR);
    world_set(&s_w, 2, L - 1, 8, BLOCK_TORCH);
    CHECK_EQ_INT(door_put(&far, 0, L, 8, BLOCK_DOOR), 0);
    CHECK_EQ_INT(door_put(&far, 2, L, 8, BLOCK_DOOR), 0);
    CHECK_EQ_INT(door_put(&far, 0, L + 2, 0, BLOCK_DOOR), 0); /* on a door's top */
    CHECK_EQ_INT(door_pair(0, L, 8) + door_pair(2, L, 8) + world_get(&s_w, 0, L + 2, 0), 0);
    world_set(&s_w, 4, L - 1, 8, BLOCK_GLASS); /* glass is solid: it stands on that */
    CHECK_EQ_INT(door_put(&far, 4, L, 8, BLOCK_DOOR), 1);
    /* Room for both halves: not under a block; a plant gives way. */
    world_set(&s_w, 6, L - 1, 8, BLOCK_STONE);
    world_set(&s_w, 6, L + 1, 8, BLOCK_STONE);
    CHECK_EQ_INT(door_put(&far, 6, L, 8, BLOCK_DOOR), 0);
    CHECK_EQ_INT(world_get(&s_w, 6, L, 8), BLOCK_AIR);
    world_set(&s_w, 8, L - 1, 8, BLOCK_STONE);
    world_set(&s_w, 8, L, 8, BLOCK_POPPY);
    world_set(&s_w, 8, L + 1, 8, BLOCK_POPPY);
    CHECK_EQ_INT(door_put(&far, 8, L, 8, BLOCK_DOOR), 1);
    CHECK_EQ_INT(door_pair(8, L, 8), 1000 * BLOCK_DOOR + BLOCK_DOOR + 8);
    /* Not into water, nor with its top above the world. */
    world_set(&s_w, 10, L - 1, 8, BLOCK_STONE);
    world_set(&s_w, 10, L, 8, BLOCK_WATER);
    CHECK_EQ_INT(door_put(&far, 10, L, 8, BLOCK_DOOR), 0);
    CHECK_EQ_INT(door_pair(10, L, 8), 1000 * BLOCK_WATER);
    world_set(&s_w, 12, WORLD_HEIGHT - 2, 8, BLOCK_STONE);
    CHECK_EQ_INT(door_put(&far, 12, WORLD_HEIGHT - 1, 8, BLOCK_DOOR), 0);
    CHECK_EQ_INT(world_get(&s_w, 12, WORLD_HEIGHT - 1, 8), BLOCK_AIR);
    /* Not where the player is, in either cell. */
    world_set(&s_w, 16, L - 1, 8, BLOCK_STONE);
    world_set(&s_w, 18, L - 1, 8, BLOCK_STONE);
    CHECK_EQ_INT(door_put(&low, 16, L, 8, BLOCK_DOOR), 0);
    CHECK_EQ_INT(door_put(&high, 18, L, 8, BLOCK_DOOR), 0);
    CHECK_EQ_INT(door_pair(16, L, 8) + door_pair(18, L, 8), 0);
    CHECK_EQ_INT(door_put(&far, 16, L, 8, BLOCK_DOOR), 1); /* the instrument: the spot itself is fine */
}

/* Breaking either half takes both; so does breaking what it stands on. */
static void door_break(void)
{
    Player far = { 30.5f, (float)L, 30.5f, 0.0f, true };
    int x;

    test_world_cleared(&s_w);
    for (x = 0; x < 12; x += 2) {
        world_set(&s_w, x, L - 1, 0, BLOCK_STONE);
        door_put(&far, x, L, 0, BLOCK_DOOR + 1);
    }
    CHECK_EQ_INT(world_break(&s_w, 0, L, 0), 1);
    CHECK_EQ_INT(door_pair(0, L, 0), 0);
    CHECK_EQ_INT(world_break(&s_w, 2, L + 1, 0), 1);
    CHECK_EQ_INT(door_pair(2, L, 0), 0);
    CHECK_EQ_INT(world_break(&s_w, 4, L - 1, 0), 1);
    CHECK_EQ_INT(door_pair(4, L - 1, 0) + world_get(&s_w, 4, L + 1, 0), 0);
    CHECK_EQ_INT(door_toggle(&s_w, &far, 6, L, 0), 1); /* open, the same */
    CHECK_EQ_INT(world_break(&s_w, 6, L - 1, 0), 1);
    CHECK_EQ_INT(door_pair(6, L, 0), 0);
    CHECK_EQ_INT(door_pair(8, L, 0), 1000 * (BLOCK_DOOR + 1) + BLOCK_DOOR + 9); /* the next door on */
    CHECK_EQ_INT(world_get(&s_w, 8, L - 1, 0), BLOCK_STONE);
    /* A lone upper half does not stand on anything: it stays. */
    world_set(&s_w, 20, L - 1, 0, BLOCK_STONE);
    world_set(&s_w, 20, L, 0, BLOCK_DOOR + 8);
    CHECK_EQ_INT(world_break(&s_w, 20, L - 1, 0), 1);
    CHECK_EQ_INT(world_get(&s_w, 20, L, 0), BLOCK_DOOR + 8);
    /* Not another door's half above: a lower half's other half only. */
    world_set(&s_w, 22, L, 0, BLOCK_DOOR);
    world_set(&s_w, 22, L + 1, 0, BLOCK_DOOR + 9);
    CHECK_EQ_INT(world_break(&s_w, 22, L, 0), 1);
    CHECK_EQ_INT(world_get(&s_w, 22, L + 1, 0), BLOCK_DOOR + 9);
}

/* Survival: a door broken either way drops one door; what stood on a block
 * drops from the cell above it. */
static void door_drops(void)
{
    Dropped d;
    int k, doors = 0, cobble = 0, up = 0;

    dropped_init(&d);
    CHECK_EQ_INT(use_broke(&d, &k_survival, 5u, 0, L, 0, BLOCK_DOOR + 13, BLOCK_AIR, BLOCK_AIR), 1);
    CHECK_EQ_INT(use_broke(&d, &k_survival, 5u, 4, L - 1, 0, BLOCK_STONE, BLOCK_DOOR + 2, ITEM_WOOD_PICKAXE), 2);
    for (k = 0; k < DROPPED_MAX; k++)
        if (d.d[k].live) {
            doors += d.d[k].id == BLOCK_DOOR ? d.d[k].count : 0;
            cobble += d.d[k].id == BLOCK_COBBLESTONE;
            up += d.d[k].id == BLOCK_DOOR && fabsf(d.d[k].x - 4.5f) < 1e-4f && d.d[k].y >= (float)L;
        }
    CHECK_EQ_INT(doors, 2);
    CHECK_EQ_INT(cobble, 1);
    CHECK_EQ_INT(up, 1);
}

/* L swings both halves together, from either half; never shut on the
 * player; nothing that is not a door. */
static void door_swing(void)
{
    Player far = { 30.5f, (float)L, 30.5f, 0.0f, true };
    Player in = { 0.5f, (float)L, 0.5f, 0.0f, true };            /* standing in the doorway */
    Player head = { 0.5f, (float)L - 1.0f, 0.5f, 0.0f, true };   /* only the head in its lower cell */
    Player above = { 0.5f, (float)L + 1.5f, 0.5f, 0.0f, false }; /* only in its upper cell */

    test_world_cleared(&s_w);
    world_set(&s_w, 0, L - 1, 0, BLOCK_STONE);
    CHECK_EQ_INT(door_put(&far, 0, L, 0, BLOCK_DOOR + 1), 1);
    CHECK_EQ_INT(door_toggle(&s_w, &far, 0, L, 0), 1);
    CHECK_EQ_INT(door_pair(0, L, 0), 1000 * (BLOCK_DOOR + 5) + BLOCK_DOOR + 13);
    CHECK_EQ_INT(door_toggle(&s_w, &far, 0, L + 1, 0), 1); /* from the top */
    CHECK_EQ_INT(door_pair(0, L, 0), 1000 * (BLOCK_DOOR + 1) + BLOCK_DOOR + 9);
    CHECK_EQ_INT(door_toggle(&s_w, &in, 0, L, 0), 1); /* opening is never stopped */
    CHECK_EQ_INT(door_toggle(&s_w, &in, 0, L, 0), 0);
    CHECK_EQ_INT(door_toggle(&s_w, &head, 0, L + 1, 0), 0);
    CHECK_EQ_INT(door_toggle(&s_w, &above, 0, L, 0), 0);
    CHECK_EQ_INT(door_pair(0, L, 0), 1000 * (BLOCK_DOOR + 5) + BLOCK_DOOR + 13);
    CHECK_EQ_INT(door_toggle(&s_w, &far, 0, L, 0), 1); /* the instrument: from away, it shuts */
    CHECK_EQ_INT(door_pair(0, L, 0), 1000 * (BLOCK_DOOR + 1) + BLOCK_DOOR + 9);
    /* Not a door; a lone half alone; another door's half left be. */
    CHECK_EQ_INT(door_toggle(&s_w, &far, 0, L - 1, 0), 0);
    CHECK_EQ_INT(door_toggle(&s_w, &far, 5, L, 5), 0);
    CHECK_EQ_INT(world_get(&s_w, 0, L - 1, 0), BLOCK_STONE);
    world_set(&s_w, 4, L, 0, BLOCK_DOOR + 2);
    CHECK_EQ_INT(door_toggle(&s_w, &far, 4, L, 0), 1);
    CHECK_EQ_INT(door_pair(4, L, 0), 1000 * (BLOCK_DOOR + 6));
    world_set(&s_w, 6, L, 0, BLOCK_DOOR);
    world_set(&s_w, 6, L + 1, 0, BLOCK_DOOR + 11);
    CHECK_EQ_INT(door_toggle(&s_w, &far, 6, L, 0), 1);
    CHECK_EQ_INT(door_pair(6, L, 0), 1000 * (BLOCK_DOOR + 4) + BLOCK_DOOR + 11);
}

/* A floor and a door at x 3; walk +x from x 0.5 for two seconds. */
static float door_walk_to(int door)
{
    Player p = { 0.5f, (float)L, 0.5f, 0.0f, true };
    float top = p.y;
    int i, x, z;

    test_world_cleared(&s_w);
    for (z = -3; z <= 3; z++)
        for (x = -3; x <= 12; x++)
            world_set(&s_w, x, L - 1, z, BLOCK_STONE);
    world_set(&s_w, 3, L, 0, door);
    world_set(&s_w, 3, L + 1, 0, block_door_other(door));
    for (i = 0; i < 60; i++) {
        player_step(&p, &s_w, WALK, 0.0f, DT);
        top = p.y > top ? p.y : top;
    }
    CHECK_EQ_INT(top < (float)L + 0.01f, 1); /* two high: no hop onto it */
    return p.x;
}

/* A shut door stops the player, its whole cell; an open one does not. */
static void door_walk(void)
{
    int b, bad = 0;

    test_world_cleared(&s_w);
    for (b = BLOCK_DOOR; b <= BLOCK_DOOR_END; b++) {
        world_set(&s_w, 0, L, 0, b);
        bad += player_solid(&s_w, 0, L, 0) != block_door_shut(b);
    }
    world_set(&s_w, 0, L, 0, BLOCK_GLASS); /* the instrument: a solid block */
    CHECK_EQ_INT(player_solid(&s_w, 0, L, 0), 1);
    CHECK_EQ_INT(bad, 0);
    /* Its panel on the near side or the far one: the whole cell stops it. */
    CHECK_NEAR(door_walk_to(BLOCK_DOOR + 2), 3.0f - PLAYER_HALF, 1e-3f);
    CHECK_NEAR(door_walk_to(BLOCK_DOOR), 3.0f - PLAYER_HALF, 1e-3f);
    /* Open, swung to the doorway's side: straight through. */
    CHECK_EQ_INT(door_walk_to(BLOCK_DOOR + 6) > 6.0f, 1);
    CHECK_EQ_INT(door_walk_to(BLOCK_DOOR + 4) > 6.0f, 1);
}

void test_door_use(void)
{
    door_place();
    door_break();
    door_drops();
    door_swing();
    door_walk();
}
