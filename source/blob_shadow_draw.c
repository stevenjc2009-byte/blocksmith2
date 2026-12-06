#include <3ds.h>

#include "blob_shadow_draw.h"
#include "blocktex.h"
#include "gpu.h"
#include "gpu_pipe.h"

/* LIGHT-12 (blob_shadow_draw.h). */

static MeshVertex *s_v; /* (BLOB_SHADOWS_MAX + 1) squares, linear memory, made on first use */
static FrameMem s_v_mem; /* OPT-3: two sets with OVERLAP (gpu_pipe.h) */

static MeshVertex *buffer(void)
{
    s_v = gpu_frame_mem(&s_v_mem, (BLOB_SHADOWS_MAX + 1) * BLOB_SHADOW_VERTS * sizeof *s_v);
    return s_v;
}

static void draw(const MeshVertex *v, int n, const Mat4 *mvp)
{
    if (n <= 0)
        return;
    GSPGPU_FlushDataCache(v, n * sizeof *v);
    gpu_see_through(true);
    gpu_draw(v, n, mvp);
    gpu_see_through(false);
}

void blob_shadows_draw(const Creatures *cs, const World *w, const Camera *cam, const Mat4 *mvp)
{
    int pick[BLOB_SHADOWS_MAX], i, n, got = 0;
    float uv[4];

    if (!buffer())
        return;
    blocktex_tile_uv(TILE_BLOB_SHADOW, uv);
    n = blob_shadow_pick(cs, cam->x, cam->y, cam->z, pick);
    for (i = 0; i < n; i++) {
        const Creature *c = &cs->c[pick[i]];

        got += blob_shadow_quad(w, c->x, c->y, c->z, creature_half(c->kind), uv, s_v + got);
    }
    draw(s_v, got, mvp);
}

void blob_shadow_player_draw(const World *w, const Player *p, const Mat4 *mvp)
{
    float uv[4];
    MeshVertex *v;

    if (!buffer())
        return;
    blocktex_tile_uv(TILE_BLOB_SHADOW, uv);
    v = s_v + BLOB_SHADOWS_MAX * BLOB_SHADOW_VERTS;
    draw(v, blob_shadow_quad(w, p->x, p->y, p->z, PLAYER_HALF, uv, v), mvp);
}

void blob_shadow_draw_exit(void)
{
    gpu_frame_mem_free(&s_v_mem);
    s_v = NULL;
}
