#include <3ds.h>
#include <math.h>

#include "block.h"
#include "blocktex.h"
#include "build.h"
#include "build_view.h"
#include "gpu.h"
#include "gpu_pipe.h"
#include "hand.h"
#include "mesh.h"
#include "meshes.h"
#include "world_coords.h"

/* The build tools in the game (build_view.h, row 9-12). */

#define BUILD_VIEW_CHUNKS 1   /* chunk meshes rebuilt a frame */
#define BUILD_VIEW_HOLD 6     /* no new batch while this many chunks wait */
#define BUILD_VIEW_QUEUE 4096 /* chunks waiting: a batch touches at most 4 a cell */
#define BAR 0.05f             /* the outline's bars: thickness */
#define BAR_GROW 0.02f        /* and how far outside the blocks */
#define VERTS_MAX (3 * 12 * MESH_BLOCK_VERTS)

static int s_edit[BUILD_BATCH][3];
static int s_wait[BUILD_VIEW_QUEUE][3]; /* chunks to rebuild: cx, cz, a y in it */
static int s_waiting;
static MeshVertex *s_verts;
static FrameMem s_verts_mem; /* OPT-3: two sets with OVERLAP (gpu_pipe.h) */

/* Queue chunk (cx, cz) for a rebuild, once. */
static void queue(int cx, int cz, int y)
{
    int i;

    for (i = 0; i < s_waiting; i++)
        if (s_wait[i][0] == cx && s_wait[i][1] == cz)
            return;
    if (s_waiting < BUILD_VIEW_QUEUE) {
        s_wait[s_waiting][0] = cx;
        s_wait[s_waiting][1] = cz;
        s_wait[s_waiting][2] = y;
        s_waiting++;
    }
}

/* The chunks the n edits change (each and the ones its edge touches). */
static void queue_edits(const World *w, int n)
{
    int touched[WORLD_TOUCHED_MAX][2], i, k, m;

    for (i = 0; i < n; i++) {
        m = world_touched_chunks(w, s_edit[i][0], s_edit[i][2], touched);
        for (k = 0; k < m; k++)
            queue(touched[k][0], touched[k][1], s_edit[i][1]);
    }
}

bool build_view_frame(const SurviveParts *sp, float dt)
{
    Build *bd = build_get();
    int n, k;

    if (sp->rules->mode != GAMEMODE_CREATIVE)
        return true;
    build_tick(bd, dt);
    if (bd->req != BREQ_NONE) {
        BuildAim aim = { false, 0, 0, 0, 0 };
        RayHit hit;

        if (hand_looked_at(sp->world, sp->cam, &hit)) {
            aim.hit = true;
            aim.x = hit.x;
            aim.y = hit.y;
            aim.z = hit.z;
        }
        aim.axis = fabsf(sinf(sp->cam->yaw)) > fabsf(cosf(sp->cam->yaw)) ? 0 : 2; /* BUILD-3: MIRROR */
        build_act(bd, sp->world, sp->rules->mode, aim, hotbar_block(sp->hotbar));
    }
    if (s_waiting < BUILD_VIEW_HOLD) {
        n = build_step(bd, sp->world, s_edit);
        queue_edits(sp->world, n);
    }
    for (k = 0; k < BUILD_VIEW_CHUNKS && s_waiting > 0; k++) {
        int *c = s_wait[--s_waiting]; /* the last queued first: fine, all get done */

        /* The chunk's own middle: touches only it (and the light it spreads). */
        if (!meshes_rebuild_around(sp->world, c[0] * CHUNK_SIZE + CHUNK_SIZE / 2, c[2],
                                   c[1] * CHUNK_SIZE + CHUNK_SIZE / 2))
            return false;
    }
    return true;
}

/* Bar from (x0, y0, z0) to (x1, y1, z1), tinted. Returns its vertex count. */
static int bar(MeshVertex *out, const float lo[3], const float hi[3], const float tint[3])
{
    int face, i;

    for (face = 0; face < FACE_COUNT; face++)
        mesh_face(out + face * MESH_FACE_VERTS, 0.0f, 0.0f, 0.0f, face, TILE_SNOW);
    for (i = 0; i < MESH_BLOCK_VERTS; i++) {
        out[i].x = lo[0] + out[i].x * (hi[0] - lo[0]);
        out[i].y = lo[1] + out[i].y * (hi[1] - lo[1]);
        out[i].z = lo[2] + out[i].z * (hi[2] - lo[2]);
        out[i].r *= tint[0];
        out[i].g *= tint[1];
        out[i].b *= tint[2];
        out[i].t = 1.0f;
    }
    return MESH_BLOCK_VERTS;
}

/* The twelve edges of the blocks lo..hi, inclusive. */
static int outline(MeshVertex *out, const int lo[3], const int hi[3], const float tint[3])
{
    float p0[3], p1[3], bl[3], bh[3];
    int a, c, k, j, n = 0;

    for (k = 0; k < 3; k++) {
        p0[k] = (float)lo[k] - BAR_GROW;
        p1[k] = (float)hi[k] + 1.0f + BAR_GROW;
    }
    for (a = 0; a < 3; a++)
        for (c = 0; c < 4; c++) { /* c's two bits: which end of each of the other two axes */
            for (k = 0, j = 0; k < 3; k++) {
                int far = k != a && (c >> j++ & 1);

                bl[k] = k == a || !far ? p0[k] : p1[k] - BAR;
                bh[k] = k == a ? p1[k] : far ? p1[k] : p0[k] + BAR;
            }
            n += bar(out + n, bl, bh, tint);
        }
    return n;
}

void build_view_draw(const SurviveParts *sp, const Mat4 *mvp)
{
    static const float red[3] = { 1.0f, 0.35f, 0.35f }, blue[3] = { 0.4f, 0.6f, 1.0f },
                       gold[3] = { 1.0f, 0.85f, 0.3f };
    const Build *bd = build_get();
    int n = 0, lo[3], hi[3];

    if (sp->rules->mode != GAMEMODE_CREATIVE || (!bd->has_a && !bd->has_b))
        return;
    s_verts = gpu_frame_mem(&s_verts_mem, VERTS_MAX * sizeof *s_verts);
    if (!s_verts)
        return;
    if (bd->has_a)
        n += outline(s_verts + n, bd->a, bd->a, red);
    if (bd->has_b)
        n += outline(s_verts + n, bd->b, bd->b, blue);
    if (build_box(bd, lo, hi))
        n += outline(s_verts + n, lo, hi, gold);
    GSPGPU_FlushDataCache(s_verts, n * sizeof *s_verts);
    gpu_draw(s_verts, n, mvp);
}

void build_view_exit(void)
{
    gpu_frame_mem_free(&s_verts_mem);
    s_verts = NULL;
}
