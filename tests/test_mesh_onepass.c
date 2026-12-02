#include <stdlib.h>
#include <string.h>

#include "block.h"
#include "chunk_mesh.h"
#include "mesh_job.h"
#include "mesh_pack.h"
#include "test.h"
#include "world.h"

/* opt-mesh (12-02): a mesh job builds each band of face layers once,
 * straight into its scratch list, and takes the length built as the
 * count. It counts a band first only when the list is too short for it
 * (the first chunk after the list was given back, or the biggest yet), and
 * the mesh comes out the same either way. */

static World s_w;

static void *o_room(void *ctx, size_t bytes, int cx, int cz)
{
    (void)ctx;
    (void)cx;
    (void)cz;
    return malloc(bytes);
}

static void o_release(void *ctx, void *p)
{
    (void)ctx;
    free(p);
}

static void o_flush(void *ctx, const void *p, size_t bytes)
{
    (void)ctx;
    (void)p;
    (void)bytes;
}

/* Chunk (cx, cz)'s job against its blocks' mesh built whole and packed:
 * the same bytes? Returns how many bands it counted. */
static int job_counts(int cx, int cz)
{
    const Chunk *nb[NB_COUNT], *c;
    MeshJobOps ops = { o_room, o_release, o_flush, NULL };
    MeshJob j;
    MeshVertex *v;
    PackedVertex *p;
    float ox = (float)(cx * CHUNK_SIZE), oz = (float)(cz * CHUNK_SIZE);
    int faces, n, q;

    world_neighbours(&s_w, cx, cz, nb);
    c = world_chunk(&s_w, cx, cz);
    faces = chunk_mesh_count(c, nb);
    v = malloc((size_t)(faces + 1) * MESH_FACE_VERTS * sizeof *v);
    p = malloc((size_t)(faces + 1) * MESH_QUAD_VERTS * sizeof *p);
    n = chunk_mesh_build(c, nb, ox, oz, v, faces * MESH_FACE_VERTS);
    q = n > 0 ? mesh_pack(v, n, ox, oz, p) : 0;
    mesh_job_start(&j, c, nb, cx, cz);
    mesh_job_finish(&j, &ops);
    CHECK_EQ_INT(j.result, MESHES_BUILT);
    CHECK_EQ_INT(q > 0, 1);
    CHECK_EQ_INT(j.packed && j.verts == q && memcmp(j.mesh, p, (size_t)q * sizeof *p) == 0, 1);
    free(j.mesh);
    free(j.water);
    free(v);
    free(p);
    return j.counts;
}

static int ground(int x, int z)
{
    int y = WORLD_HEIGHT - 1;

    while (y > 0 && world_get(&s_w, x, y, z) == BLOCK_AIR)
        y--;
    return y;
}

void test_mesh_onepass(void)
{
    int cx, cz, again = 0;

    test_world_small(&s_w, 2026u);
    world_set(&s_w, -1, ground(-1, 5) + 1, 5, BLOCK_TORCH);

    /* The list given back: the first job counts what did not fit. */
    mesh_job_release();
    CHECK_EQ_INT(job_counts(-1, 0) > 0, 1);
    /* Now it holds that chunk: built once, nothing counted. */
    CHECK_EQ_INT(job_counts(-1, 0), 0);
    /* Every chunk, twice: the second time never counts (the list has
     * grown to the biggest yet). */
    for (cz = SMALL_MIN; cz < SMALL_MIN + SMALL_CHUNKS; cz++)
        for (cx = SMALL_MIN; cx < SMALL_MIN + SMALL_CHUNKS; cx++) {
            (void)job_counts(cx, cz);
            again += job_counts(cx, cz);
        }
    CHECK_EQ_INT(again, 0);
    mesh_job_release();
    world_release(&s_w);
}
