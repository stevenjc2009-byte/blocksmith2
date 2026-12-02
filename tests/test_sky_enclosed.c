#include "block.h"
#include "sky_enclosed.h"
#include "test.h"

/* PERF-3: sky_enclosed() says "shut in" only when sure. The rooms are built
 * in the small test world (blocks -32 to 31 on x and z, 0 to 255 on y). */

static World s_w;

#define FLOOR_Y 20 /* the room's floor; its eye at y 22.5 */

static bool enclosed(void)
{
    return sky_enclosed(&s_w, 0.5f, 22.5f, 0.5f);
}

/* A hollow box of stone, inside x, z -r..r and y FLOOR_Y+1 .. FLOOR_Y+h. */
static void room(int r, int h)
{
    int x, y, z;

    test_world_cleared(&s_w);
    sky_enclosed_reset();
    for (y = FLOOR_Y; y <= FLOOR_Y + h + 1; y++)
        for (z = -r - 1; z <= r + 1; z++)
            for (x = -r - 1; x <= r + 1; x++)
                world_set(&s_w, x, y, z, x < -r || x > r || z < -r || z > r || y == FLOOR_Y || y > FLOOR_Y + h
                                             ? BLOCK_STONE
                                             : BLOCK_AIR);
}

static void test_closed_and_open(void)
{
    test_world_cleared(&s_w);
    sky_enclosed_reset();
    CHECK_EQ_INT(enclosed(), 0); /* open ground: the sky is there */
    room(3, 3);
    CHECK_EQ_INT(enclosed(), 1);
    /* A doorway at the floor, to open ground outside. */
    world_set(&s_w, 4, FLOOR_Y + 1, 0, BLOCK_AIR);
    world_set(&s_w, 4, FLOOR_Y + 2, 0, BLOCK_AIR);
    CHECK_EQ_INT(enclosed(), 0);
    world_set(&s_w, 4, FLOOR_Y + 2, 0, BLOCK_STONE); /* half shut is still open */
    CHECK_EQ_INT(enclosed(), 0);
    world_set(&s_w, 4, FLOOR_Y + 1, 0, BLOCK_STONE); /* shut: at once, no wait */
    CHECK_EQ_INT(enclosed(), 1);
    /* One hole in the roof. */
    world_set(&s_w, 1, FLOOR_Y + 4, 1, BLOCK_AIR);
    CHECK_EQ_INT(enclosed(), 0);
    world_set(&s_w, 1, FLOOR_Y + 4, 1, BLOCK_STONE);
    CHECK_EQ_INT(enclosed(), 1);
}

/* Not opaque cubes (block_opaque()): glass and ice let the sky in; leaves are
 * drawn as opaque cubes, so they are a wall. */
static void test_see_through(void)
{
    static const int k_block[] = { BLOCK_GLASS, BLOCK_ICE };
    int i;

    for (i = 0; i < 2; i++) {
        room(3, 3);
        world_set(&s_w, -4, FLOOR_Y + 2, 0, k_block[i]); /* a window onto open ground */
        CHECK_EQ_INT(enclosed(), 0);
        world_set(&s_w, -4, FLOOR_Y + 2, 0, BLOCK_STONE);
        CHECK_EQ_INT(enclosed(), 1);
        world_set(&s_w, 0, FLOOR_Y + 4, 0, k_block[i]); /* a skylight */
        CHECK_EQ_INT(enclosed(), 0);
    }
    room(3, 3);
    world_set(&s_w, -4, FLOOR_Y + 2, 0, BLOCK_OAK_LEAVES);
    CHECK_EQ_INT(enclosed(), 1);
}

/* A block of stone round a room (x, z -2..2, y FLOOR_Y+1..+2) and a tunnel
 * from it along +x, len blocks long, one wide and two high; with a mouth, its
 * end wall is open to the ground beyond. */
static void tunnel(int len, bool mouth)
{
    int x, y, z;

    test_world_cleared(&s_w);
    sky_enclosed_reset();
    for (y = FLOOR_Y; y <= FLOOR_Y + 3; y++)
        for (z = -3; z <= 3; z++)
            for (x = -3; x <= 4 + len; x++)
                world_set(&s_w, x, y, z, BLOCK_STONE);
    for (y = FLOOR_Y + 1; y <= FLOOR_Y + 2; y++) {
        for (z = -2; z <= 2; z++)
            for (x = -2; x <= 2; x++)
                world_set(&s_w, x, y, z, BLOCK_AIR);
        for (x = 3; x < 3 + len + (mouth ? 2 : 0); x++)
            world_set(&s_w, x, y, 0, BLOCK_AIR);
    }
}

/* Where the answer is "open" because it cannot be sure. */
static void test_unsure(void)
{
    int x, y, z;

    room(3, 3);
    CHECK_EQ_INT(sky_enclosed(&s_w, 3.5f, FLOOR_Y + 2.5f, 3.5f), 1); /* beside the wall, still inside */
    CHECK_EQ_INT(sky_enclosed(&s_w, 4.5f, FLOOR_Y + 2.5f, 0.5f), 0); /* the eye in the wall itself */
    CHECK_EQ_INT(sky_enclosed(&s_w, 200.5f, 22.5f, 0.5f), 0);        /* not loaded */
    /* Buried in solid stone (no open neighbour to leak through): still not shut in. */
    for (y = 29; y <= 33; y++)
        for (z = -2; z <= 2; z++)
            for (x = -2; x <= 2; x++)
                world_set(&s_w, x, y, z, BLOCK_STONE);
    CHECK_EQ_INT(sky_enclosed(&s_w, 0.5f, 31.5f, 0.5f), 0);
    /* A hall too big to be sure of: shut in all round, but wider than the reach. */
    room(SKY_ENCLOSED_REACH + 6, 3);
    CHECK_EQ_INT(sky_enclosed(&s_w, 0.5f, 22.5f, 0.5f), 0);
    /* A tunnel cut through solid stone from a small room: its length decides. */
    tunnel(10, false);
    CHECK_EQ_INT(enclosed(), 1); /* 10 blocks, no mouth: shut in */
    tunnel(10, true);
    CHECK_EQ_INT(enclosed(), 0); /* the same with a mouth to open ground */
    tunnel(24, false);
    CHECK_EQ_INT(enclosed(), 0); /* past the reach: not sure, though no mouth */
    room(15, 3); /* walled in all round, but 31 x 31 x 3 cells: more than SKY_ENCLOSED_CELLS */
    CHECK_EQ_INT(enclosed(), 0);
    /* Walled in on every side but the one facing land that is not loaded. */
    test_world_cleared(&s_w);
    sky_enclosed_reset();
    for (y = FLOOR_Y; y <= FLOOR_Y + 3; y++)
        for (z = -3; z <= 3; z++)
            for (x = 27; x <= 31; x++)
                world_set(&s_w, x, y, z, x == 27 || y == FLOOR_Y || y == FLOOR_Y + 3 || z == -3 || z == 3
                                             ? BLOCK_STONE
                                             : BLOCK_AIR);
    CHECK_EQ_INT(sky_enclosed(&s_w, 29.5f, 22.5f, 0.5f), 0);
    /* Down and up: the bottom of the world is not a wall to trust. */
    test_world_cleared(&s_w);
    sky_enclosed_reset();
    for (z = -2; z <= 2; z++)
        for (x = -2; x <= 2; x++)
            world_set(&s_w, x, 5, z, BLOCK_STONE);
    CHECK_EQ_INT(sky_enclosed(&s_w, 0.5f, 6.5f, 0.5f), 0);
}

/* An edit that bypasses world_set() (a server's) is seen within SKY_ENCLOSED_AGE calls. */
static void test_bypass(void)
{
    int k, last = 1;
    Chunk *c;

    room(3, 3);
    CHECK_EQ_INT(enclosed(), 1);
    c = (Chunk *)world_chunk(&s_w, 0, 0);
    chunk_set(c, 4, FLOOR_Y + 2, 0, BLOCK_AIR); /* a hole in the wall: no world_set() */
    chunk_set(c, 4, FLOOR_Y + 1, 0, BLOCK_AIR);
    for (k = 0; k < SKY_ENCLOSED_AGE + 2 && last; k++)
        last = enclosed();
    CHECK_EQ_INT(last, 0);
}

void test_sky_enclosed(void)
{
    test_closed_and_open();
    test_see_through();
    test_unsure();
    test_bypass();
}
