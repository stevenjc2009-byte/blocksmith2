#include <stdlib.h>
#include <string.h>

#include "mat4.h"
#include "mesh_pack.h"
#include "seed.h"
#include "test.h"
#include "test_mesh_edit.h"

#include "../source/meshes.c"
#include "../source/meshes_job.c"
#include "../source/meshes_build.c"

/* medit- (12-01): the game's own meshes.c and meshes_job.c, run on the PC
 * (tests/3ds.h stands in for libctru): a block broken or placed, on a
 * chunk's border, or a torch put in or taken out, while that chunk's mesh
 * job is part done. The way hand.c does it: world_set(), then
 * meshes_rebuild_cell() (OPT-4: was meshes_rebuild_around()). The job goes on a piece a frame (meshes_stream()
 * with MESHES_FRAME) until every chunk in view is meshed again; every mesh
 * must then be exactly what a fresh whole build of the edited world gives. */

void gpu_draw(const MeshVertex *v, int n, const Mat4 *m)
{
    (void)v;
    (void)n;
    (void)m;
}

/* OPT-4: what meshes_draw() drew, for test_mesh_draw.c (test_mesh_edit.h). */
int mesh_edit_draws;
const void *mesh_edit_draw_at[MESH_EDIT_DRAWS];
int mesh_edit_draw_faces[MESH_EDIT_DRAWS];

void gpu_draw_packed(const void *v, int f, float ox, float oz, const Mat4 *m)
{
    if (mesh_edit_draws < MESH_EDIT_DRAWS) {
        mesh_edit_draw_at[mesh_edit_draws] = v;
        mesh_edit_draw_faces[mesh_edit_draws] = f;
    }
    mesh_edit_draws++;
    (void)ox;
    (void)oz;
    (void)m;
}

void gpu_see_through(bool on)
{
    (void)on;
}

void gpu_water_animate(uint64_t ms)
{
    (void)ms;
}

#define VIEW STREAM_VIEW_DEFAULT
#define TX 1 /* the chunk whose job is part done: (1, 0) */
#define TZ 0

static World s_ew;

static void *e_room(void *ctx, size_t bytes, int cx, int cz)
{
    (void)ctx;
    (void)cx;
    (void)cz;
    return malloc(bytes);
}

static void e_release(void *ctx, void *p)
{
    (void)ctx;
    free(p);
}

static void e_flush(void *ctx, const void *p, size_t bytes)
{
    (void)ctx;
    (void)p;
    (void)bytes;
}

static const MeshJobOps k_e_ops = { e_room, e_release, e_flush, NULL };

static bool e_all_meshed(void)
{
    int cx, cz;

    for (cz = -VIEW; cz <= VIEW; cz++)
        for (cx = -VIEW; cx <= VIEW; cx++)
            if (!s_meshed[world_slot(cz)][world_slot(cx)])
                return false;
    return true;
}

/* Frames (one piece each) until nothing is left to build; -1 if it never ends. */
static int e_settle(void)
{
    int n;

    for (n = 0; n < 5000; n++) {
        if (!meshes_stream(&s_ew, 0, 0, VIEW, MESHES_FRAME))
            return -1;
        if (!s_job.on && e_all_meshed())
            return n;
    }
    return -1;
}

/* The mesh in every slot, against a fresh whole build of it now. */
static int e_wrong_meshes(void)
{
    int cx, cz, bad = 0;
    MeshJobOps o = k_e_ops;

    for (cz = -VIEW; cz <= VIEW; cz++)
        for (cx = -VIEW; cx <= VIEW; cx++) {
            int i = world_slot(cx), j = world_slot(cz);
            const Chunk *nb[NB_COUNT];
            MeshJob ref;
            size_t bytes;
            bool ok;

            world_neighbours(&s_ew, cx, cz, nb);
            mesh_job_start(&ref, world_chunk(&s_ew, cx, cz), nb, cx, cz);
            mesh_job_finish(&ref, &o);
            bytes = (size_t)ref.verts * (ref.packed ? sizeof(PackedVertex) : sizeof(MeshVertex));
            ok = ref.result == MESHES_BUILT && s_verts[j][i] == ref.verts && s_packed[j][i] == ref.packed &&
                 s_water_verts[j][i] == ref.water_verts &&
                 memcmp(s_band[j][i], ref.band, sizeof ref.band) == 0 && /* OPT-4 */
                 (ref.verts == 0 || memcmp(s_mesh[j][i], ref.mesh, bytes) == 0) &&
                 (ref.water_verts == 0 ||
                  memcmp(s_water[j][i], ref.water, (size_t)ref.water_verts * sizeof(PackedVertex)) == 0);
            if (!ok) {
                printf("  chunk (%d,%d): verts %d vs %d, water %d vs %d\n", cx, cz, s_verts[j][i],
                       ref.verts, s_water_verts[j][i], ref.water_verts);
                bad++;
            }
            e_release(NULL, ref.mesh);
            e_release(NULL, ref.water);
        }
    return bad;
}

static int e_top_y(int x, int z)
{
    int y;

    for (y = WORLD_HEIGHT - 1; y > 0; y--)
        if (world_get(&s_ew, x, y, z) != BLOCK_AIR)
            return y;
    return 0;
}

/* The edits, as hand.c does one: set the block, then rebuild round it. */
enum {
    E_BREAK_IN,
    E_PLACE_BORDER,
    E_PLACE_NEIGHBOUR_BORDER,
    E_TORCH_BORDER,
    E_TORCH_IN,
    E_TORCH_OUT,
    E_ALL,
    E_COUNT
};

static const char *const k_names[E_COUNT] = { "break inside",    "place on border", "place in neighbour's border",
                                              "torch on border", "torch inside",    "torch taken out",
                                              "all of them" };

static void edit_one(int kind)
{
    int x, z, y;

    switch (kind) {
    case E_BREAK_IN:
        x = TX * CHUNK_SIZE + 8;
        z = TZ * CHUNK_SIZE + 8;
        y = e_top_y(x, z);
        world_set(&s_ew, x, y, z, BLOCK_AIR);
        break;
    case E_PLACE_BORDER:
        x = TX * CHUNK_SIZE;
        z = TZ * CHUNK_SIZE + 8;
        y = e_top_y(x, z) + 1;
        world_set(&s_ew, x, y, z, BLOCK_STONE);
        break;
    case E_PLACE_NEIGHBOUR_BORDER:
        x = TX * CHUNK_SIZE - 1;
        z = TZ * CHUNK_SIZE + 8;
        y = e_top_y(x, z) + 1;
        world_set(&s_ew, x, y, z, BLOCK_STONE);
        break;
    case E_TORCH_BORDER:
        x = TX * CHUNK_SIZE + CHUNK_SIZE - 1;
        z = TZ * CHUNK_SIZE + 4;
        y = e_top_y(x, z) + 1;
        world_set(&s_ew, x, y, z, BLOCK_TORCH);
        break;
    case E_TORCH_IN:
        x = TX * CHUNK_SIZE + 6;
        z = TZ * CHUNK_SIZE + 6;
        y = e_top_y(x, z) + 1;
        world_set(&s_ew, x, y, z, BLOCK_TORCH);
        break;
    default: /* E_TORCH_OUT: the torch of E_TORCH_IN, if there */
        x = TX * CHUNK_SIZE + 6;
        z = TZ * CHUNK_SIZE + 6;
        y = e_top_y(x, z);
        if (world_get(&s_ew, x, y, z) == BLOCK_TORCH)
            world_set(&s_ew, x, y, z, BLOCK_AIR);
        break;
    }
    CHECK_EQ_INT(meshes_rebuild_cell(&s_ew, x, y, z), 1);
}

static void e_edit(int kind)
{
    int k;

    if (kind != E_ALL) {
        edit_one(kind);
        return;
    }
    for (k = 0; k < E_ALL; k++)
        edit_one(k);
}

/* The target chunk's mesh thrown away, its job begun and `pieces` of it
 * run; true if it is still running then. */
static bool e_begin_job(int pieces)
{
    int n;

    free_mesh(world_slot(TX), world_slot(TZ));
    for (n = 0; n < pieces; n++)
        if (!meshes_stream(&s_ew, 0, 0, VIEW, MESHES_FRAME))
            return false;
    return s_job.on && s_job.cx == TX && s_job.cz == TZ;
}

void test_mesh_edit(void)
{
    uint32_t seed = 0;
    int kind, pieces, steps[6], ns, k;

    CHECK_EQ_INT(seed_from_text("2026", &seed), 1);
    world_init(&s_ew, seed);
    CHECK_EQ_INT(e_settle() >= 0, 1);
    CHECK_EQ_INT(e_wrong_meshes(), 0);
    /* How many frames the target's job takes. */
    free_mesh(world_slot(TX), world_slot(TZ));
    pieces = e_settle();
    CHECK_EQ_INT(pieces > 4, 1);
    ns = 0;
    steps[ns++] = 1;          /* the light */
    steps[ns++] = 2;          /* the sky light */
    steps[ns++] = 3;          /* the first rows */
    steps[ns++] = pieces / 2; /* the middle */
    steps[ns++] = pieces - 1; /* all but the last piece */
    steps[ns++] = pieces;     /* the last */
    for (kind = 0; kind < E_COUNT; kind++)
        for (k = 0; k < ns; k++) {
            bool running = e_begin_job(steps[k]);

            printf("medit: %s, after %d of %d pieces (%s)\n", k_names[kind], steps[k], pieces,
                   running ? "job on" : "job over");
            e_edit(kind);
            CHECK_EQ_INT(e_settle() >= 0, 1);
            CHECK_EQ_INT(s_job.on, 0);
            CHECK_EQ_INT(e_wrong_meshes(), 0);
        }
}

/* msky- (12-01): sky light carried across a chunk border by an edit. A flat
 * stone roof over chunks (0,0) and (1,0), low over the ground; a hole broken
 * in it at x = 18 (chunk 1, 2 cells from the border) pours sky light under
 * the roof, over the border into chunk 0. meshes_rebuild_around() must leave
 * chunk 0 stale (stale_box()) and rebuild it to what a fresh build gives.
 * Then the hole is plugged and the shadow comes back the same way. */
static void e_sky_roof(void)
{
    int x, z, top = 0, roof;

    for (z = -4; z < 20; z++)
        for (x = 0; x < 2 * CHUNK_SIZE; x++)
            if (e_top_y(x, z) > top)
                top = e_top_y(x, z);
    roof = top + 3;
    for (z = -4; z < 20; z++)
        for (x = 0; x < 2 * CHUNK_SIZE; x++)
            world_set(&s_ew, x, roof, z, BLOCK_STONE);
    for (z = -VIEW; z <= VIEW; z++)
        for (x = -VIEW; x <= VIEW; x++)
            free_mesh(world_slot(x), world_slot(z));
}

static void e_sky_edit(int x, int y, int z, int block, const char *what)
{
    int i0 = world_slot(0), j0 = world_slot(0);

    world_set(&s_ew, x, y, z, block);
    CHECK_EQ_INT(meshes_rebuild_cell(&s_ew, x, y, z), 1);
    printf("msky: %s\n", what);
    CHECK_EQ_INT(s_meshed[j0][i0], 0); /* the next chunk is stale at once */
    CHECK_EQ_INT(e_settle() >= 0, 1);
    CHECK_EQ_INT(e_wrong_meshes(), 0); /* and rebuilt with the new light */
}

void test_mesh_sky_edit(void)
{
    uint32_t seed = 0;
    int roof, x = CHUNK_SIZE + 2, z = 8;

    CHECK_EQ_INT(seed_from_text("2026", &seed), 1);
    world_init(&s_ew, seed);
    CHECK_EQ_INT(e_settle() >= 0, 1);
    e_sky_roof();
    CHECK_EQ_INT(e_settle() >= 0, 1);
    CHECK_EQ_INT(e_wrong_meshes(), 0);
    for (roof = WORLD_HEIGHT - 1; roof > 0; roof--)
        if (world_get(&s_ew, x, roof, z) == BLOCK_STONE && world_get(&s_ew, x, roof + 1, z) == BLOCK_AIR)
            break;
    e_sky_edit(x, roof, z, BLOCK_AIR, "roof broken, sky light into the next chunk");
    e_sky_edit(x, roof, z, BLOCK_STONE, "roof plugged, shadow back in the next chunk");
}

/* OPT-4: for test_mesh_part.c (test_mesh_edit.h). */
World *mesh_edit_world(void)
{
    return &s_ew;
}

int mesh_edit_settle(void)
{
    return e_settle();
}

int mesh_edit_wrong(void)
{
    return e_wrong_meshes();
}

/* The stream's job begun on chunk (cx, cz), its old mesh kept: true if it
 * is still running after one frame. */
bool mesh_edit_job_begun(int cx, int cz)
{
    meshes_job_meshed(cx, cz, false);
    if (!meshes_stream(&s_ew, 0, 0, VIEW, MESHES_FRAME))
        return false;
    return s_job.on && s_job.cx == cx && s_job.cz == cz;
}
