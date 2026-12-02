#include <stdlib.h>

#include "block.h"
#include "mesh_job.h"
#include "test.h"
#include "world.h"

/* opt-mesh (12-02), OPT-17: the mesh jobs' scratch list, grown to the
 * biggest chunk built, goes back to the heap once no band has been built
 * for MESH_JOB_IDLE_FRAMES frames in a row, and not before: building now
 * and then (an edit every few seconds) keeps it, with no malloc a frame. */

static World s_w;

static void *i_room(void *ctx, size_t bytes, int cx, int cz)
{
    (void)ctx;
    (void)cx;
    (void)cz;
    return malloc(bytes);
}

static void i_release(void *ctx, void *p)
{
    (void)ctx;
    free(p);
}

static void i_flush(void *ctx, const void *p, size_t bytes)
{
    (void)ctx;
    (void)p;
    (void)bytes;
}

/* Build chunk (cx, cz)'s meshes whole, as meshes_job_now() does. */
static void build(int cx, int cz)
{
    const Chunk *nb[NB_COUNT];
    MeshJobOps ops = { i_room, i_release, i_flush, NULL };
    MeshJob j;

    world_neighbours(&s_w, cx, cz, nb);
    mesh_job_start(&j, world_chunk(&s_w, cx, cz), nb, cx, cz);
    mesh_job_finish(&j, &ops);
    CHECK_EQ_INT(j.result, MESHES_BUILT);
    free(j.mesh);
    free(j.water);
}

static void idle(int frames)
{
    while (frames-- > 0)
        mesh_job_idle();
}

void test_mesh_idle(void)
{
    test_world_small(&s_w, 2026u);
    mesh_job_release();
    CHECK_EQ_INT(mesh_job_scratch_bytes() == 0, 1);

    build(0, 0);
    CHECK_EQ_INT(mesh_job_scratch_bytes() > 0, 1);
    idle(MESH_JOB_IDLE_FRAMES - 1);
    CHECK_EQ_INT(mesh_job_scratch_bytes() > 0, 1); /* one frame short: kept */
    idle(1);
    CHECK_EQ_INT(mesh_job_scratch_bytes() == 0, 1); /* given back */
    idle(5);
    CHECK_EQ_INT(mesh_job_scratch_bytes() == 0, 1);

    /* A build now and then starts the count again: kept throughout. */
    build(0, 0);
    idle(MESH_JOB_IDLE_FRAMES - 1);
    build(-1, 0);
    idle(MESH_JOB_IDLE_FRAMES - 1);
    CHECK_EQ_INT(mesh_job_scratch_bytes() > 0, 1);
    idle(1);
    CHECK_EQ_INT(mesh_job_scratch_bytes() == 0, 1);

    mesh_job_release();
    world_release(&s_w);
}
