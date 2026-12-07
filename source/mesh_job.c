#include <stdlib.h>
#include <string.h>

#include "chunk_layers.h"
#include "light.h"
#include "light_sky.h"
#include "mesh_job.h"
#include "mesh_pack.h"
#include "water_mesh.h"

/* fps- (12-01): a chunk's meshes a piece at a time (mesh_job.h). */

/* The blocks' mesh is built here (the ordinary heap, not the GPU's
 * memory), then packed; it grows to the biggest chunk seen. */
static MeshVertex *s_scratch;
static int s_scratch_verts;
static int s_idle; /* opt-mesh: frames in a row with no band built (mesh_job_idle()) */

static bool grow(int verts)
{
    MeshVertex *grown;

    if (verts <= s_scratch_verts)
        return true;
    grown = realloc(s_scratch, (size_t)verts * sizeof *grown);
    if (!grown)
        return false;
    s_scratch = grown;
    s_scratch_verts = verts;
    return true;
}

static void give_back(MeshJob *j, const MeshJobOps *ops)
{
    if (j->mesh)
        ops->release(ops->ctx, j->mesh);
    if (j->water)
        ops->release(ops->ctx, j->water);
    j->mesh = NULL;
    j->water = NULL;
    j->verts = j->water_verts = 0;
}

static bool done(MeshJob *j, const MeshJobOps *ops, int result)
{
    if (result != MESHES_BUILT)
        give_back(j, ops);
    j->result = result;
    j->on = false;
    return true;
}

void mesh_job_start(MeshJob *j, const Chunk *c, const Chunk *const nb[NB_COUNT], int cx, int cz)
{
    memset(j, 0, sizeof *j);
    j->on = true;
    j->stage = MESH_JOB_LIGHT;
    j->cx = cx;
    j->cz = cz;
    j->c = c;
    memcpy(j->nb, nb, sizeof j->nb);
    chunk_face_layers(c, nb, &j->lo, &j->hi);
    j->y = j->lo;
}

/* The light of the blocks' rows (one under lo up to hi), worked out again
 * unless the last build of it stands (the blocks have not changed). */
static void light_rows(const MeshJob *j)
{
    bool kept;

    if (!light_reuse(j->c, j->nb, j->lo - 1, j->hi, &kept))
        light_build(j->c, j->nb, j->lo - 1, j->hi);
    if (!light_sky_reuse(j->c, j->nb, j->lo - 1, j->hi, &kept))
        light_sky_build(j->c, j->nb, j->lo - 1, j->hi);
}

/* opt-mesh (12-02): each band is built once, straight into what is left
 * of the scratch list, and the length built is its count. Only when it
 * does not fit (chunk_mesh_build_rows() gives -1, writing nothing past the
 * room) is the band counted, the list grown to hold it and the band built
 * again: the first chunk after mesh_job_release(), or a bigger one than
 * any yet. */
/* Rows [y0, y1) built onto the end of the scratch list. False when the job
 * ended (done() called) and must stop. */
static bool span(MeshJob *j, const MeshJobOps *ops, float ox, float oz, int y0, int y1)
{
    int n = -1, want;

    if (s_scratch)
        n = chunk_mesh_build_rows(j->c, j->nb, ox, oz, s_scratch + j->built, s_scratch_verts - j->built,
                                  y0, y1, true);
    if (n < 0) {
        want = chunk_mesh_count_rows(j->c, j->nb, y0, y1) * MESH_FACE_VERTS;
        j->counts++;
        if (!grow(j->built + want)) {
            done(j, ops, MESHES_NO_ROOM);
            return false;
        }
        n = want == 0 ? 0 : chunk_mesh_build_rows(j->c, j->nb, ox, oz, s_scratch + j->built, want, y0, y1, true);
        if (n < 0) {
            done(j, ops, MESHES_BROKEN);
            return false;
        }
        j->counted += want - n; /* as counted: built less is caught below */
    }
    j->counted += n;
    j->built += n;
    return true;
}

static bool build_rows(MeshJob *j, const MeshJobOps *ops, float ox, float oz)
{
    int top = j->y + MESH_JOB_ROWS < j->hi ? j->y + MESH_JOB_ROWS : j->hi;
    int b, edge = (j->y / MESH_BAND_ROWS + 1) * MESH_BAND_ROWS;

    light_rows(j);
    s_idle = 0;
    /* OPT-4: a piece that crosses a band edge is built in two spans, so
     * the faces under the edge are known (band[]) without more pieces. */
    if (top > edge) {
        if (!span(j, ops, ox, oz, j->y, edge))
            return true;
        j->band[edge / MESH_BAND_ROWS] = j->built / MESH_FACE_VERTS;
        if (!span(j, ops, ox, oz, edge, top))
            return true;
    } else if (!span(j, ops, ox, oz, j->y, top))
        return true;
    j->y = top;
    if (j->y % MESH_BAND_ROWS == 0)
        j->band[j->y / MESH_BAND_ROWS] = j->built / MESH_FACE_VERTS;
    if (j->y < j->hi)
        return false;
    for (b = (j->hi + MESH_BAND_ROWS - 1) / MESH_BAND_ROWS; b <= MESH_BANDS; b++)
        j->band[b] = j->built / MESH_FACE_VERTS; /* the bands over the top */
    if (j->counted > 0 && j->built <= 0)
        return done(j, ops, MESHES_BROKEN); /* count and build disagree */
    j->stage = j->built > 0 ? MESH_JOB_PACK : MESH_JOB_WATER;
    return false;
}

/* A mesh that does not pack, kept as built. */
static bool unpacked(MeshJob *j, const MeshJobOps *ops)
{
    size_t bytes = (size_t)j->built * sizeof(MeshVertex);

    ops->release(ops->ctx, j->mesh);
    if (!(j->mesh = ops->room(ops->ctx, bytes, j->cx, j->cz)))
        return done(j, ops, MESHES_NO_ROOM);
    memcpy(j->mesh, s_scratch, bytes);
    ops->flush(ops->ctx, j->mesh, bytes);
    j->verts = j->built;
    j->packed = false;
    j->stage = MESH_JOB_WATER;
    return false;
}

static bool pack(MeshJob *j, const MeshJobOps *ops, float ox, float oz)
{
    int all = j->built / MESH_FACE_VERTS, k = all - j->faces;

    if (!j->mesh &&
        !(j->mesh = ops->room(ops->ctx, (size_t)all * MESH_QUAD_VERTS * sizeof(PackedVertex), j->cx, j->cz)))
        return done(j, ops, MESHES_NO_ROOM);
    if (k > MESH_JOB_FACES)
        k = MESH_JOB_FACES;
    if (mesh_pack(s_scratch + j->faces * MESH_FACE_VERTS, k * MESH_FACE_VERTS, ox, oz,
                  (PackedVertex *)j->mesh + j->faces * MESH_QUAD_VERTS) < 0)
        return unpacked(j, ops);
    j->faces += k;
    if (j->faces < all)
        return false;
    j->verts = all * MESH_QUAD_VERTS;
    j->packed = true;
    ops->flush(ops->ctx, j->mesh, (size_t)j->verts * sizeof(PackedVertex));
    j->stage = MESH_JOB_WATER;
    return false;
}

static bool water(MeshJob *j, const MeshJobOps *ops)
{
    int faces = water_mesh_count(j->c, j->nb);

    if (faces == 0)
        return done(j, ops, MESHES_BUILT);
    j->water = ops->room(ops->ctx, (size_t)faces * MESH_QUAD_VERTS * sizeof(PackedVertex), j->cx, j->cz);
    if (!j->water)
        return done(j, ops, MESHES_NO_ROOM);
    j->water_verts = water_mesh_packed_after(j->c, j->nb, j->water, faces) * MESH_QUAD_VERTS; /* OPT-12 */
    if (j->water_verts <= 0)
        return done(j, ops, MESHES_BROKEN);
    ops->flush(ops->ctx, j->water, (size_t)j->water_verts * sizeof(PackedVertex));
    return done(j, ops, MESHES_BUILT);
}

bool mesh_job_step(MeshJob *j, const MeshJobOps *ops)
{
    float ox = (float)(j->cx * CHUNK_SIZE), oz = (float)(j->cz * CHUNK_SIZE);

    switch (j->stage) {
    case MESH_JOB_LIGHT:
        /* No older light stands: the chunk in a slot may be new (fxp-). */
        light_forget();
        light_sky_forget();
        if (j->lo < j->hi)
            light_build(j->c, j->nb, j->lo - 1, j->hi);
        j->stage = j->lo < j->hi ? MESH_JOB_SKY : MESH_JOB_WATER;
        return false;
    case MESH_JOB_SKY:
        light_sky_build(j->c, j->nb, j->lo - 1, j->hi);
        j->stage = MESH_JOB_BUILD;
        return false;
    case MESH_JOB_BUILD:
        return build_rows(j, ops, ox, oz);
    case MESH_JOB_PACK:
        return pack(j, ops, ox, oz);
    default:
        return water(j, ops);
    }
}

void mesh_job_finish(MeshJob *j, const MeshJobOps *ops)
{
    while (j->on && !mesh_job_step(j, ops))
        ;
}

void mesh_job_drop(MeshJob *j, const MeshJobOps *ops)
{
    if (!j->on)
        return;
    give_back(j, ops);
    j->on = false;
}

void mesh_job_release(void)
{
    free(s_scratch);
    s_scratch = NULL;
    s_scratch_verts = 0;
    s_idle = 0;
}

void mesh_job_idle(void)
{
    if (s_scratch && ++s_idle >= MESH_JOB_IDLE_FRAMES)
        mesh_job_release();
}

size_t mesh_job_scratch_bytes(void)
{
    return (size_t)s_scratch_verts * sizeof *s_scratch;
}
