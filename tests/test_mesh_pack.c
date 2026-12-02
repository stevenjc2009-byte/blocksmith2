#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "chunk_mesh.h"
#include "light.h"
#include "light_sky.h"
#include "mesh_pack.h"
#include "n3ds_budget.h"
#include "seed.h"
#include "stream.h"
#include "test.h"
#include "water_mesh.h"
#include "world.h"

/* oom- (12-01): packed chunk meshes (mesh_pack.h). On seed 2026's forest
 * north-west of spawn, where the game ran out of linear memory and quit
 * (block -95, -134): every chunk's blocks' mesh packs, comes back within
 * half a step of every part (the sky's darkness exactly), keeps its
 * triangles through the shared corner numbers, and the whole view fits
 * with room to spare, even at the longest view. */

#define AT_X (-95)
#define AT_Z (-134)
/* What the chunk meshes may take of the 32 MB of linear memory: the rest
 * holds the GPU's command list, the block picture, the sound, the
 * creatures', clouds' and hand's vertices (2.8 MB in all, measured in the
 * emulator when it ran out), the corner numbers and MESH_POOL_RESERVE,
 * and leaves room for memory in pieces. */
#define MESH_BUDGET (24u * 1024u * 1024u)
/* The same on a New 3DS with the extended memory (view-): its linear heap
 * is over 50 MB (meta/blocksmith2.rsf), so the meshes may take 32 MB, which
 * view 6 in the forest (27 MB) stays well inside. */
#define MESH_BUDGET_BIG (32u * 1024u * 1024u)

static World s_w;

/* How far apart two vertices are, part by part, over each part's step. */
static int differs(const MeshVertex *a, const MeshVertex *b)
{
    const float pos = 0.5f / MESH_PACK_POS + 1e-3f, uv = 0.5f / MESH_PACK_UV + 1e-6f;
    const float rgb = 0.5f / MESH_PACK_RGB + 1e-6f, t = 0.5f / MESH_PACK_T + 1e-6f;

    return !(fabsf(a->x - b->x) <= pos && fabsf(a->y - b->y) <= pos &&
             fabsf(a->z - b->z) <= pos && fabsf(a->u - b->u) <= uv && fabsf(a->v - b->v) <= uv &&
             fabsf(a->r - b->r) <= rgb && fabsf(a->g - b->g) <= rgb &&
             fabsf(a->b - b->b) <= rgb && fabsf(a->t - b->t) <= t &&
             floorf(a->t * 0.5f) == floorf(b->t * 0.5f));
}

/* Chunk (cx, cz)'s blocks' mesh packed and back; *packed_bytes and
 * *float_bytes add what it takes packed and as MeshVertex, *water_bytes
 * its water's (OPT-12: packed too; MeshVertex before). */
static void one_chunk(int cx, int cz, size_t *packed_bytes, size_t *float_bytes,
                      size_t *water_bytes, int *chunks_bad)
{
    static uint16_t idx[MESH_PACK_DRAW_FACES * MESH_QUAD_INDICES];
    const Chunk *c = world_chunk(&s_w, cx, cz), *nb[NB_COUNT];
    float ox = (float)(cx * CHUNK_SIZE), oz = (float)(cz * CHUNK_SIZE);
    int faces, n, q, f, k, bad = 0;
    MeshVertex *v, back;
    PackedVertex *p;

    world_neighbours(&s_w, cx, cz, nb);
    light_forget();
    light_sky_forget();
    faces = chunk_mesh_count(c, nb);
    *water_bytes += (size_t)water_mesh_count(c, nb) * MESH_QUAD_VERTS * sizeof(PackedVertex);
    if (faces == 0)
        return;
    v = malloc((size_t)faces * MESH_FACE_VERTS * sizeof *v);
    p = malloc((size_t)faces * MESH_QUAD_VERTS * sizeof *p);
    n = chunk_mesh_build(c, nb, ox, oz, v, faces * MESH_FACE_VERTS);
    q = mesh_pack(v, n, ox, oz, p);
    if (q != faces * MESH_QUAD_VERTS || faces > MESH_PACK_DRAW_FACES) {
        (*chunks_bad)++;
        printf("FAIL chunk %d,%d: %d faces packed to %d vertices\n", cx, cz, faces, q);
    } else {
        mesh_pack_indices(idx, faces);
        for (f = 0; f < faces; f++)
            for (k = 0; k < MESH_FACE_VERTS; k++) { /* each triangle corner, through the numbers */
                mesh_unpack(&p[idx[f * MESH_QUAD_INDICES + k]], ox, oz, &back);
                bad += differs(&back, &v[f * MESH_FACE_VERTS + k]);
            }
        if (bad) {
            (*chunks_bad)++;
            printf("FAIL chunk %d,%d: %d corners came back wrong\n", cx, cz, bad);
        }
    }
    *packed_bytes += (size_t)faces * MESH_QUAD_VERTS * sizeof(PackedVertex);
    *float_bytes += (size_t)faces * MESH_FACE_VERTS * sizeof(MeshVertex);
    free(v);
    free(p);
}

/* Every chunk of the view round the spot; *packed is what the view's
 * meshes take now (blocks and water packed), *old as before. */
static void view_meshes_at(int bx, int bz, int view, size_t *packed, size_t *old)
{
    int pcx = block_to_chunk(bx), pcz = block_to_chunk(bz), cx, cz, bad = 0;
    size_t pb = 0, fb = 0, wb = 0;

    for (cz = pcz - view - 1; cz <= pcz + view + 1; cz++)
        for (cx = pcx - view - 1; cx <= pcx + view + 1; cx++)
            if (!world_chunk(&s_w, cx, cz))
                world_load(&s_w, cx, cz);
    for (cz = pcz - view; cz <= pcz + view; cz++)
        for (cx = pcx - view; cx <= pcx + view; cx++)
            one_chunk(cx, cz, &pb, &fb, &wb, &bad);
    CHECK_EQ_INT(bad, 0);
    *packed = pb + wb;
    *old = fb + wb / sizeof(PackedVertex) / MESH_QUAD_VERTS * MESH_FACE_VERTS * sizeof(MeshVertex);
    printf("     (oom-: spot %d, %d, view %d: chunk meshes %.2f MB, were %.2f MB)\n", bx,
           bz, view, *packed / 1048576.0, *old / 1048576.0);
}

static void view_meshes(int view, size_t *packed, size_t *old)
{
    view_meshes_at(AT_X, AT_Z, view, packed, old);
}

/* A face of six vertices laid out 0 1 2 0 2 3, at (x, y, z) in chunk
 * corner (0, 0). */
static void face(MeshVertex out[MESH_FACE_VERTS], float x, float y, float z)
{
    static const int corner[MESH_FACE_VERTS] = { 0, 1, 2, 0, 2, 3 };
    int k;

    for (k = 0; k < MESH_FACE_VERTS; k++) {
        MeshVertex *m = &out[k];

        m->x = x + (float)(corner[k] == 1 || corner[k] == 2);
        m->y = y + (float)(corner[k] >= 2);
        m->z = z;
        m->u = 0.25f + 0.0625f * (float)corner[k];
        m->v = 0.5f;
        m->r = m->g = m->b = 0.8f;
        m->t = 2.0f * 17.0f + 0.25f; /* torch a quarter, the sky's darkness 17 */
    }
}

static void made_up(void)
{
    MeshVertex v[2 * MESH_FACE_VERTS], back;
    PackedVertex p[2 * MESH_QUAD_VERTS];

    face(v, 3.0f, 70.0f, 5.0f);
    face(v + MESH_FACE_VERTS, -1.5f, 127.0f, 15.0f);
    CHECK_EQ_INT(mesh_pack(v, 2 * MESH_FACE_VERTS, 0.0f, 0.0f, p), 2 * MESH_QUAD_VERTS);
    mesh_unpack(&p[3], 0.0f, 0.0f, &back); /* the first face's last corner: its vertex 5 */
    CHECK_EQ_INT(differs(&back, &v[5]), 0);
    CHECK_NEAR(back.t, 34.25, 1e-6);
    mesh_unpack(&p[MESH_QUAD_VERTS + 1], 0.0f, 0.0f, &back);
    CHECK_EQ_INT(differs(&back, &v[MESH_FACE_VERTS + 1]), 0);
    CHECK_EQ_INT(p[0].a, 255);
    /* What does not pack is turned away whole. */
    CHECK_EQ_INT(mesh_pack(v, MESH_FACE_VERTS - 1, 0.0f, 0.0f, p), -1);
    v[3].u += 0.001f; /* the second triangle not on the first's corner 0 */
    CHECK_EQ_INT(mesh_pack(v, MESH_FACE_VERTS, 0.0f, 0.0f, p), -1);
    face(v, 3.0f, 70.0f, 5.0f);
    v[4].y += 1.0f; /* nor on its corner 2 */
    CHECK_EQ_INT(mesh_pack(v, MESH_FACE_VERTS, 0.0f, 0.0f, p), -1);
    face(v, 3.0f, 70.0f, 5.0f);
    CHECK_EQ_INT(mesh_pack(v, MESH_FACE_VERTS, -300.0f, 0.0f, p), -1); /* 303 from the corner */
    CHECK_EQ_INT(mesh_pack(v, MESH_FACE_VERTS, 0.0f, 0.0f, p), MESH_QUAD_VERTS);
    v[0].r = v[3].r = 1.5f; /* brighter than a byte holds */
    CHECK_EQ_INT(mesh_pack(v, MESH_FACE_VERTS, 0.0f, 0.0f, p), -1);
    face(v, 3.0f, 70.0f, 5.0f);
    v[1].t = NAN;
    CHECK_EQ_INT(mesh_pack(v, MESH_FACE_VERTS, 0.0f, 0.0f, p), -1);
    face(v, 3.0f, 70.0f, 5.0f);
    v[2].u = v[4].u = 2.5f; /* past what 16 bits hold in 16384ths */
    CHECK_EQ_INT(mesh_pack(v, MESH_FACE_VERTS, 0.0f, 0.0f, p), -1);
}

static void corner_numbers(void)
{
    static uint16_t idx[MESH_PACK_DRAW_FACES * MESH_QUAD_INDICES];
    static const int order[MESH_QUAD_INDICES] = { 0, 1, 2, 0, 2, 3 };
    int f, k, bad = 0;

    mesh_pack_indices(idx, MESH_PACK_DRAW_FACES);
    for (f = 0; f < MESH_PACK_DRAW_FACES; f++)
        for (k = 0; k < MESH_QUAD_INDICES; k++)
            bad += idx[f * MESH_QUAD_INDICES + k] != f * MESH_QUAD_VERTS + order[k];
    CHECK_EQ_INT(bad, 0);
    CHECK_EQ_INT(idx[MESH_PACK_DRAW_FACES * MESH_QUAD_INDICES - 1], 65535);
}

void test_mesh_pack(void)
{
    static const int spot[4][2] = { { 8, 8 }, { 300, -200 }, { -600, 450 }, { 1500, 1500 } };
    uint32_t seed = 0;
    int v;
    size_t now, old;
    int k;

    made_up();
    corner_numbers();
    CHECK_EQ_INT(seed_from_text("2026", &seed), 1);
    world_init(&s_w, seed);
    view_meshes(STREAM_VIEW_DEFAULT, &now, &old);
    CHECK_EQ_INT(old > 28u * 1024u * 1024u, 1); /* what ran out: over 28 MB before */
    CHECK_EQ_INT(now * 3 < old, 1);
    view_meshes(STREAM_VIEW_MAX, &now, &old);
    CHECK_EQ_INT(now <= MESH_BUDGET, 1);
    /* The New 3DS's view 6 (view- 12-01), the forest and other spots. */
    view_meshes(STREAM_VIEW_MAX + 1, &now, &old);
    CHECK_EQ_INT(now <= MESH_BUDGET_BIG, 1);
    CHECK_EQ_INT(now > MESH_BUDGET, 1); /* it really needs the extended memory */
    for (k = 0; k < 4; k++) {
        view_meshes_at(spot[k][0], spot[k][1], STREAM_VIEW_MAX + 1, &now, &old);
        CHECK_EQ_INT(now <= MESH_BUDGET_BIG, 1);
    }
    /* Row 9-10: views 7 and 8 never take more than n3ds_budget.h says per
     * mesh, which is what n3ds_view_fit() sizes them by. */
    for (v = STREAM_VIEW_MAX + 2; v <= STREAM_VIEW_MAX_NEW; v++) {
        view_meshes(v, &now, &old);
        CHECK_EQ_INT(now <= n3ds_mesh_need(v), 1);
        for (k = 0; k < 4; k++) {
            view_meshes_at(spot[k][0], spot[k][1], v, &now, &old);
            CHECK_EQ_INT(now <= n3ds_mesh_need(v), 1);
        }
    }
}
