#include <string.h>

#include "block.h"
#include "dim.h"
#include "test.h"
#include "test_dim1.h"
#include "under_link.h"
#include "under_portal.h"
#include "world.h"

/* DIM-2: one rift frame for every dimension; the block in its keystone
 * (the top corner past the doorway's far end) picks where it leads from
 * home. Obsidian there (a plain frame) is the underworld, as before. */

static void keys(void)
{
    CHECK_EQ_INT(dim_of_key(BLOCK_OBSIDIAN), DIM_UNDER);
    CHECK_EQ_INT(dim_of_key(BLOCK_AIR), -1);
    CHECK_EQ_INT(dim_of_key(BLOCK_STONE), -1);
    CHECK_EQ_INT(dim_info(DIM_HOME)->key, 0); /* home: no keystone */
}

static void frame(void)
{
    static World w;
    UnderGate g = { { 4, 70, 4 }, 0 }, f;
    int c[3], i, k;

    world_init(&w, 2026);
    w.dim = DIM_HOME;
    for (k = -1; k <= 1; k++)
        for (i = -1; i <= 1; i++)
            world_load(&w, i, k);
    under_gate_build_key(&w, &g, DIM_UNDER);
    under_gate_cell(&g, UNDER_KEY_U, UNDER_KEY_V, c);
    CHECK_EQ_INT(world_get(&w, c[0], c[1], c[2]), BLOCK_OBSIDIAN);
    CHECK_EQ_INT(under_gate_find(&w, 4, 71, 4, &f), 1);
    CHECK_EQ_INT(under_gate_key(&w, &f), DIM_UNDER);
    CHECK_EQ_INT(under_gate_to(&w, &f), DIM_UNDER); /* home -> the underworld */
    w.dim = DIM_UNDER;
    CHECK_EQ_INT(under_gate_to(&w, &f), DIM_HOME); /* any other -> home */
    w.dim = DIM_HOME;
    world_set(&w, c[0], c[1], c[2], BLOCK_STONE); /* not a key: no frame */
    CHECK_EQ_INT(under_gate_find(&w, 4, 71, 4, &f), 0);
    under_gate_cell(&g, -1, UNDER_KEY_V, c); /* a key only counts in the keystone */
    world_set(&w, c[0], c[1], c[2], BLOCK_STONE);
    under_gate_build_key(&w, &g, DIM_HOME); /* home and nonsense: plain */
    under_gate_cell(&g, UNDER_KEY_U, UNDER_KEY_V, c);
    CHECK_EQ_INT(world_get(&w, c[0], c[1], c[2]), BLOCK_OBSIDIAN);
    under_gate_build_key(&w, &g, DIM_COUNT + 3);
    CHECK_EQ_INT(world_get(&w, c[0], c[1], c[2]), BLOCK_OBSIDIAN);
    CHECK_EQ_INT(under_gate_find(&w, 4, 71, 4, &f), 1);
    world_release(&w);
}

void test_dim_gates(void)
{
    keys();
    frame();
}
