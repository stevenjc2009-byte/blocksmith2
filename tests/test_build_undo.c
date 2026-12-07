#include <string.h>

#include "block.h"
#include "build.h"
#include "shape_world.h"
#include "test.h"
#include "under.h"

/* BUILD-1: undo for the creative build tools. Each edit's changed cells
 * come back exactly (block and state), newest edit first; cells outside
 * the edit are never touched; undo is forgotten across dimensions; the
 * store drops the oldest edit, never a half of one. */

static World s_w;
static Build s_b;
static int s_edit[BUILD_BATCH][3];

static void fresh(void)
{
    test_world_cleared(&s_w);
    build_init(&s_b);
}

static void act(BuildReq req, int held, const int at[3])
{
    BuildAim aim = { at != NULL, at ? at[0] : 0, at ? at[1] : 0, at ? at[2] : 0, 0 };

    s_b.req = req;
    build_act(&s_b, &s_w, GAMEMODE_CREATIVE, aim, held);
}

static int run(void)
{
    int total = 0;

    while (build_busy(&s_b))
        total += build_step(&s_b, &s_w, s_edit);
    return total;
}

static void mark(int ax, int ay, int az, int bx, int by, int bz)
{
    const int a[3] = { ax, ay, az }, b[3] = { bx, by, bz };

    act(BREQ_MARK_A, BLOCK_STONE, a);
    act(BREQ_MARK_B, BLOCK_STONE, b);
}

/* A sum over every cell of the test area: block and state, so any one
 * cell put back wrong changes it. */
static unsigned long area_sum(void)
{
    unsigned long s = 0;
    int x, y, z;

    for (z = -20; z <= 20; z++)
        for (x = -20; x <= 20; x++)
            for (y = 0; y <= 40; y++)
                s = s * 31u + (unsigned)world_get(&s_w, x, y, z) * 7u +
                    (unsigned)world_shape_state(&s_w, x, y, z);
    return s;
}

static void bu_fill_back(void)
{
    unsigned long before, after_fill;

    fresh();
    world_set(&s_w, 2, 10, 2, BLOCK_DIRT);
    world_set_shape(&s_w, 3, 10, 2, BLOCK_OAK_STAIRS, 2); /* a turned stair inside the box */
    world_set(&s_w, 9, 10, 2, BLOCK_DIRT);                /* outside the box */
    before = area_sum();
    CHECK_EQ_INT(build_undo_steps(&s_b), 0);
    mark(0, 10, 0, 4, 12, 4);
    act(BREQ_FILL, BLOCK_STONE, NULL);
    CHECK_EQ_INT(run(), 75);
    CHECK_EQ_INT(build_undo_steps(&s_b), 1);
    after_fill = area_sum();
    CHECK_EQ_INT(after_fill != before, 1);
    act(BREQ_UNDO, BLOCK_STONE, NULL);
    CHECK_EQ_INT(build_busy(&s_b), 1); /* a job, batch by batch */
    CHECK_EQ_INT(run(), 75);           /* each changed cell, put back */
    CHECK_EQ_INT(area_sum() == before, 1);
    CHECK_EQ_INT(world_get(&s_w, 2, 10, 2), BLOCK_DIRT);
    CHECK_EQ_INT(world_get(&s_w, 3, 10, 2), BLOCK_OAK_STAIRS);
    CHECK_EQ_INT(world_shape_state(&s_w, 3, 10, 2), 2); /* its state too */
    CHECK_EQ_INT(world_get(&s_w, 1, 11, 1), BLOCK_AIR);
    CHECK_EQ_INT(build_undo_steps(&s_b), 0);
    act(BREQ_UNDO, BLOCK_STONE, NULL);
    CHECK_EQ_INT(build_busy(&s_b), 0);
    CHECK_EQ_INT(s_b.note, BNOTE_NO_UNDO);
}

static void bu_newest_first(void)
{
    unsigned long s0, s1;

    fresh();
    s0 = area_sum();
    mark(0, 10, 0, 3, 10, 3);
    act(BREQ_FILL, BLOCK_STONE, NULL);
    run();
    s1 = area_sum();
    mark(2, 10, 2, 6, 11, 6); /* overlaps the first */
    act(BREQ_WALL, BLOCK_DIRT, NULL);
    run();
    act(BREQ_LINE, BLOCK_GLASS, NULL);
    run();
    CHECK_EQ_INT(build_undo_steps(&s_b), 3);
    act(BREQ_UNDO, 0, NULL);
    run();
    act(BREQ_UNDO, 0, NULL);
    run();
    CHECK_EQ_INT(area_sum() == s1, 1); /* back to just after the first */
    CHECK_EQ_INT(world_get(&s_w, 2, 10, 2), BLOCK_STONE);
    act(BREQ_UNDO, 0, NULL);
    run();
    CHECK_EQ_INT(area_sum() == s0, 1);
    /* Filling what is there changes nothing: no step kept. */
    mark(0, 0, 0, 0, 0, 0);
    act(BREQ_FILL, BLOCK_AIR, NULL);
    run();
    CHECK_EQ_INT(build_undo_steps(&s_b), 0);
}

static void bu_paste_and_busy(void)
{
    const int at[3] = { 10, 10, 10 };
    unsigned long s0;

    fresh();
    world_set(&s_w, 0, 10, 0, BLOCK_DIRT);
    mark(0, 10, 0, 1, 11, 1);
    act(BREQ_COPY, 0, NULL);
    world_set(&s_w, 11, 11, 11, BLOCK_GLASS); /* pasted air will clear it */
    s0 = area_sum();
    act(BREQ_PASTE, 0, at);
    run();
    CHECK_EQ_INT(world_get(&s_w, 11, 11, 11), BLOCK_AIR);
    CHECK_EQ_INT(world_get(&s_w, 10, 11, 10), BLOCK_DIRT);
    act(BREQ_UNDO, 0, NULL);
    run();
    CHECK_EQ_INT(area_sum() == s0, 1);
    CHECK_EQ_INT(world_get(&s_w, 11, 11, 11), BLOCK_GLASS);
    /* UNDO while an edit runs: refused, the edit runs on. */
    mark(-16, 9, -16, 15, 40, 15);
    act(BREQ_FILL, BLOCK_STONE, NULL);
    build_step(&s_b, &s_w, s_edit);
    act(BREQ_UNDO, 0, NULL);
    CHECK_EQ_INT(s_b.note, BNOTE_BUSY);
    CHECK_EQ_INT(s_b.job.op, BOP_FILL);
    run();
    act(BREQ_UNDO, 0, NULL);
    CHECK_EQ_INT(run(), 32768);
    CHECK_EQ_INT(world_get(&s_w, 0, 20, 0), BLOCK_AIR);
}

static void bu_store_limits(void)
{
    int i;

    fresh();
    /* Three full-size edits: the store keeps the two newest whole. */
    for (i = 0; i < 3; i++) {
        mark(-16, 9, -16, 15, 40, 15);
        act(BREQ_FILL, i == 1 ? BLOCK_DIRT : (i == 0 ? BLOCK_STONE : BLOCK_GLASS), NULL);
        run();
    }
    CHECK_EQ_INT(build_undo_steps(&s_b), 2);
    act(BREQ_UNDO, 0, NULL);
    run();
    CHECK_EQ_INT(world_get(&s_w, 0, 20, 0), BLOCK_DIRT);
    act(BREQ_UNDO, 0, NULL);
    run();
    CHECK_EQ_INT(world_get(&s_w, 0, 20, 0), BLOCK_STONE); /* the oldest was dropped whole */
    CHECK_EQ_INT(build_undo_steps(&s_b), 0);
    /* More small edits than steps: the oldest go. */
    fresh();
    for (i = 0; i < BUILD_UNDO_STEPS + 3; i++) {
        mark(i, 10, 0, i, 10, 0);
        act(BREQ_FILL, BLOCK_STONE, NULL);
        run();
    }
    CHECK_EQ_INT(build_undo_steps(&s_b), BUILD_UNDO_STEPS);
    for (i = 0; i < BUILD_UNDO_STEPS; i++) {
        act(BREQ_UNDO, 0, NULL);
        run();
    }
    CHECK_EQ_INT(world_get(&s_w, BUILD_UNDO_STEPS + 2, 10, 0), BLOCK_AIR);
    CHECK_EQ_INT(world_get(&s_w, 3, 10, 0), BLOCK_AIR);
    CHECK_EQ_INT(world_get(&s_w, 2, 10, 0), BLOCK_STONE); /* the three oldest stay */
    CHECK_EQ_INT(world_get(&s_w, 0, 10, 0), BLOCK_STONE);
}

static void bu_dimension(void)
{
    fresh();
    mark(0, 10, 0, 2, 10, 2);
    act(BREQ_FILL, BLOCK_STONE, NULL);
    run();
    s_w.dim = UNDER_BELOW; /* the player went through the rift */
    world_set(&s_w, 1, 10, 1, BLOCK_DIRT);
    act(BREQ_UNDO, 0, NULL);
    CHECK_EQ_INT(build_busy(&s_b), 0);
    CHECK_EQ_INT(s_b.note, BNOTE_NO_UNDO);
    CHECK_EQ_INT(world_get(&s_w, 1, 10, 1), BLOCK_DIRT); /* nothing written here */
    CHECK_EQ_INT(build_undo_steps(&s_b), 0);
    s_w.dim = UNDER_OVER;
    /* Survival: UNDO does nothing. */
    mark(0, 10, 0, 2, 10, 2);
    act(BREQ_FILL, BLOCK_GLASS, NULL);
    run();
    s_b.req = BREQ_UNDO;
    build_act(&s_b, &s_w, GAMEMODE_SURVIVAL, (BuildAim){ false, 0, 0, 0, 0 }, 0);
    CHECK_EQ_INT(build_busy(&s_b), 0);
    CHECK_EQ_INT(build_undo_steps(&s_b), 1);
    { char t[32]; s_b.note = BNOTE_NO_UNDO; build_note_text(&s_b, t); CHECK_EQ_INT(strcmp(t, "NOTHING TO UNDO"), 0); }
}

void test_build_undo(void)
{
    bu_fill_back();
    bu_newest_first();
    bu_paste_and_busy();
    bu_store_limits();
    bu_dimension();
}
