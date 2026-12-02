#include <stdlib.h>
#include <string.h>

#include "chunk_layers.h"
#include "chunk_mesh.h"
#include "light.h"
#include "light_sky.h"
#include "mesh_job.h"
#include "mesh_pack.h"
#include "seed.h"
#include "stream_work.h"
#include "test.h"
#include "water_mesh.h"
#include "world.h"

/* fps- (12-01): a chunk's meshes a piece at a time (mesh_job.h) and the
 * stream's jobs within a budget (stream_work.h). Walking into new chunks at
 * seed 2026 dropped an Old 3DS to 19-25 fps: each chunk's meshes took a
 * whole frame and more. Built in pieces, with the light of the rows worked
 * out by others between them, they must come out exactly as built whole. */

static World s_w;

/* Memory for a job: malloc, counted; room() number fail (from 0) fails. */
typedef struct {
    int live, rooms, fail;
} Mem;

static void *t_room(void *ctx, size_t bytes, int cx, int cz)
{
    Mem *m = ctx;

    (void)cx;
    (void)cz;
    if (m->rooms++ == m->fail)
        return NULL;
    m->live++;
    return malloc(bytes);
}

static void t_release(void *ctx, void *p)
{
    Mem *m = ctx;

    if (p) {
        m->live--;
        free(p);
    }
}

static void t_flush(void *ctx, const void *p, size_t bytes)
{
    (void)ctx;
    (void)p;
    (void)bytes;
}

/* A chunk's meshes built whole, the way meshes.c built them before. */
typedef struct {
    MeshVertex *v;
    PackedVertex *p, *wp;
    int n, q, wn;
} Whole;

static const Chunk *chunk_at(int cx, int cz, const Chunk *nb[NB_COUNT])
{
    world_neighbours(&s_w, cx, cz, nb);
    return world_chunk(&s_w, cx, cz);
}

static void whole(int cx, int cz, Whole *r)
{
    const Chunk *nb[NB_COUNT], *c = chunk_at(cx, cz, nb);
    float ox = (float)(cx * CHUNK_SIZE), oz = (float)(cz * CHUNK_SIZE);
    int faces = chunk_mesh_count(c, nb), water = water_mesh_count(c, nb);
    MeshVertex *wv;

    r->v = malloc((size_t)(faces + 1) * MESH_FACE_VERTS * sizeof *r->v);
    r->p = malloc((size_t)(faces + 1) * MESH_QUAD_VERTS * sizeof *r->p);
    wv = malloc((size_t)(water + 1) * MESH_FACE_VERTS * sizeof *wv);
    r->wp = malloc((size_t)(water + 1) * MESH_QUAD_VERTS * sizeof *r->wp);
    r->n = chunk_mesh_build(c, nb, ox, oz, r->v, faces * MESH_FACE_VERTS);
    r->q = r->n > 0 ? mesh_pack(r->v, r->n, ox, oz, r->p) : 0;
    r->wn = mesh_pack(wv, water_mesh_build(c, nb, ox, oz, wv, water * MESH_FACE_VERTS), ox, oz, r->wp);
    free(wv);
    CHECK_EQ_INT(r->n, faces * MESH_FACE_VERTS);
}

static void whole_free(Whole *r)
{
    free(r->v);
    free(r->p);
    free(r->wp);
}

/* Somebody else's light worked out between pieces (another chunk's). */
static void clobber(int cx, int cz)
{
    const Chunk *nb[NB_COUNT], *c = chunk_at(cx + 1, cz, nb);

    light_build(c, nb, 40, 90);
    light_sky_build(c, nb, 40, 90);
}

/* Chunk (cx, cz)'s blocks' mesh built in bands of band face layers: the
 * same vertices as built whole? With reuse, each band takes the light the
 * last worked out (clobbered: worked out by another chunk between). */
static void bands(int cx, int cz, const Whole *r, int band, bool reuse, bool clob)
{
    const Chunk *nb[NB_COUNT], *c = chunk_at(cx, cz, nb);
    int lo, hi, y, top, want, got, counted = 0, n = 0, bad = 0;
    MeshVertex *out = malloc((size_t)(r->n + 1) * sizeof *out);

    chunk_face_layers(c, nb, &lo, &hi);
    light_forget();
    light_sky_forget();
    for (y = lo; y < hi; y = top) {
        top = y + band < hi ? y + band : hi;
        want = chunk_mesh_count_rows(c, nb, y, top) * MESH_FACE_VERTS;
        counted += want;
        if (n + want > r->n) {
            bad++;
            break;
        }
        got = chunk_mesh_build_rows(c, nb, (float)(cx * CHUNK_SIZE), (float)(cz * CHUNK_SIZE),
                                    out + n, want, y, top, reuse);
        bad += got != want;
        n += got > 0 ? got : 0;
        if (clob)
            clobber(cx, cz);
    }
    CHECK_EQ_INT(bad, 0);
    CHECK_EQ_INT(counted, r->n);
    CHECK_EQ_INT(n, r->n);
    CHECK_EQ_INT(n == r->n && memcmp(out, r->v, (size_t)n * sizeof *out) == 0, 1);
    free(out);
}

/* How many pieces a job on chunk (cx, cz) takes (mesh_job.h). */
static int pieces_for(int cx, int cz, const Whole *r)
{
    const Chunk *nb[NB_COUNT], *c = chunk_at(cx, cz, nb);
    int lo, hi, faces = r->n / MESH_FACE_VERTS;

    chunk_face_layers(c, nb, &lo, &hi);
    if (lo >= hi)
        return 2;
    return 2 + (hi - lo + MESH_JOB_ROWS - 1) / MESH_JOB_ROWS +
           (faces + MESH_JOB_FACES - 1) / MESH_JOB_FACES + 1;
}

/* A job on chunk (cx, cz), stepped to the end: the meshes built whole? */
static void job(int cx, int cz, const Whole *r, bool clob)
{
    const Chunk *nb[NB_COUNT], *c = chunk_at(cx, cz, nb);
    Mem m = { 0, 0, -1 };
    MeshJobOps ops = { t_room, t_release, t_flush, &m };
    MeshJob j;
    int steps = 0;

    mesh_job_start(&j, c, nb, cx, cz);
    for (;;) {
        steps++;
        if (mesh_job_step(&j, &ops) || steps > 10000)
            break;
        if (clob)
            clobber(cx, cz);
    }
    CHECK_EQ_INT(j.on, 0);
    CHECK_EQ_INT(j.result, MESHES_BUILT);
    CHECK_EQ_INT(steps, pieces_for(cx, cz, r));
    CHECK_EQ_INT(j.packed, r->q > 0);
    CHECK_EQ_INT(j.verts, r->q);
    CHECK_EQ_INT(j.verts == r->q && (r->q == 0 || memcmp(j.mesh, r->p, (size_t)r->q * sizeof *r->p) == 0), 1);
    CHECK_EQ_INT(j.water_verts, r->wn);
    CHECK_EQ_INT(j.water_verts == r->wn &&
                     (r->wn == 0 || memcmp(j.water, r->wp, (size_t)r->wn * sizeof *r->wp) == 0), 1);
    t_release(&m, j.mesh);
    t_release(&m, j.water);
    CHECK_EQ_INT(m.live, 0);
}

/* No room for room() number fail: no room, and nothing kept. */
static void no_room(int cx, int cz, int fail)
{
    const Chunk *nb[NB_COUNT], *c = chunk_at(cx, cz, nb);
    Mem m = { 0, 0, fail };
    MeshJobOps ops = { t_room, t_release, t_flush, &m };
    MeshJob j;

    mesh_job_start(&j, c, nb, cx, cz);
    mesh_job_finish(&j, &ops);
    CHECK_EQ_INT(j.result, MESHES_NO_ROOM);
    CHECK_EQ_INT(m.live, 0);
    CHECK_EQ_INT(j.mesh == NULL && j.water == NULL, 1);
    /* Dropped half done: nothing kept either. */
    m.fail = -1;
    mesh_job_start(&j, c, nb, cx, cz);
    while (j.stage != MESH_JOB_WATER && !mesh_job_step(&j, &ops))
        ;
    CHECK_EQ_INT(m.live, 1);
    mesh_job_drop(&j, &ops);
    CHECK_EQ_INT(m.live, 0);
    CHECK_EQ_INT(j.on, 0);
}

static void one(int cx, int cz)
{
    Whole r;

    whole(cx, cz, &r);
    bands(cx, cz, &r, 1, false, false);
    bands(cx, cz, &r, 4, true, false);
    bands(cx, cz, &r, 7, true, true);
    job(cx, cz, &r, false);
    job(cx, cz, &r, true);
    whole_free(&r);
}

static void load_round(int cx, int cz, int d)
{
    int x, z;

    for (z = cz - d; z <= cz + d; z++)
        for (x = cx - d; x <= cx + d; x++)
            if (!world_chunk(&s_w, x, z))
                world_load(&s_w, x, z);
}

/* Torches on the ground of chunk (cx, cz), some under leaves. */
static void torches(int cx, int cz)
{
    static const int at[4][2] = { { 2, 3 }, { 9, 9 }, { 14, 1 }, { 5, 13 } };
    int k, y, x, z;

    for (k = 0; k < 4; k++) {
        x = cx * CHUNK_SIZE + at[k][0];
        z = cz * CHUNK_SIZE + at[k][1];
        for (y = WORLD_HEIGHT - 2; y > 0 && world_get(&s_w, x, y, z) == BLOCK_AIR; y--)
            ;
        world_set(&s_w, x, y + 1, z, BLOCK_TORCH);
    }
}

static void budget(void)
{
    StreamBudget b;
    int k, n = 0;

    stream_budget_start(&b, 100, 10, 0);
    CHECK_EQ_INT(stream_budget_more(&b, 500), 1); /* the first always */
    stream_budget_start(&b, 100, 10, 0);
    CHECK_EQ_INT(stream_budget_more(&b, 100), 1);
    CHECK_EQ_INT(stream_budget_more(&b, 109), 1);
    CHECK_EQ_INT(stream_budget_more(&b, 110), 0);
    stream_budget_start(&b, 0, 0, 3);
    for (k = 0; k < 10; k++)
        n += stream_budget_more(&b, 0);
    CHECK_EQ_INT(n, 3);
    stream_budget_start(&b, 0, 0, 0);
    for (k = n = 0; k < 100; k++)
        n += stream_budget_more(&b, 1u << 30);
    CHECK_EQ_INT(n, 100);
}

void test_mesh_job_walk(void); /* test_mesh_job_walk.c */

void test_mesh_job(void)
{
    uint32_t seed = 0;
    int cx, cz, wx = 0, wz = 0, found = 0;

    budget();
    CHECK_EQ_INT(seed_from_text("2026", &seed), 1);
    world_init(&s_w, seed);
    /* The forest north-west of spawn (oom-), with torches, and a chunk of
     * ground and sea. */
    load_round(-6, -9, 2);
    torches(-6, -9);
    one(-6, -9);
    one(-5, -9);
    for (cz = -2; cz <= 2 && !found; cz++)
        for (cx = -8; cx <= -2 && !found; cx++) {
            const Chunk *nb[NB_COUNT];

            load_round(cx, cz, 1);
            if (water_mesh_count(chunk_at(cx, cz, nb), nb) > 0 && chunk_mesh_count(chunk_at(cx, cz, nb), nb) > 0) {
                wx = cx;
                wz = cz;
                found = 1;
            }
        }
    CHECK_EQ_INT(found, 1);
    load_round(wx, wz, 2);
    one(wx, wz);
    no_room(-6, -9, 0);
    no_room(wx, wz, 1);
    test_mesh_job_walk();
}
