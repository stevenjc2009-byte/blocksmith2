#include <3ds.h>
#include "blob_shadow_draw.h"
#include "build_view.h"
#include "creature.h"
#include "creature_draw.h"
#include "dropped.h"
#include "gpu.h"
#include "gpu_pipe.h"
#include "light.h"
#include "mesh.h"
#include "mine.h"
#include "survive.h"
#include "survive_fish.h"
#include "survive_play.h"
#include "survive_ride.h"
#include "survive_sign.h"
#include "survive_world.h"

/* CODE-1: survive.c's drawing, apart for its length: the drops and the
 * cracks on the block being dug (survive.h). */

static SurviveWorld *const s_sw = &g_survive_world;
/* The drops' (OPT-12: packed) and the cracks' vertices, in linear memory for the GPU, made
 * on first use (as hand.c's bits): with no memory nothing is drawn, but
 * mining and picking up still work. */
static PackedVertex *s_verts;     /* DROPPED_FACES_MAX faces */
static FrameMem s_verts_mem; /* OPT-3: two sets with OVERLAP (gpu_pipe.h) */
static MeshVertex *s_crack_verts; /* MESH_BLOCK_VERTS */
static FrameMem s_crack_verts_mem; /* OPT-3: two sets with OVERLAP (gpu_pipe.h) */
/* The torch light of the block being dug, and the block it is for. */
static float s_crack_t;
static int s_crack_at[3];

/* The torch light for the cracks: worked out once for each block dug. */
static float crack_light(const World *w)
{
    if (!s_sw->crack_lit || s_sw->mine.x != s_crack_at[0] || s_sw->mine.y != s_crack_at[1] ||
        s_sw->mine.z != s_crack_at[2]) {
        s_crack_t = light_world_t(w, s_sw->mine.x, s_sw->mine.y, s_sw->mine.z); /* overnight 11-30: torch and sky */
        s_crack_at[0] = s_sw->mine.x;
        s_crack_at[1] = s_sw->mine.y;
        s_crack_at[2] = s_sw->mine.z;
        s_sw->crack_lit = true;
    }
    return s_crack_t;
}

void survive_draw(const SurviveParts *sp, const Mat4 *mvp)
{
    Creatures *cs;
    int i, n;

    cs = survive_animals(); /* its start() */
    survive_ride_draw(sp, mvp); /* row 6-06c */
    survive_sign_draw(sp, mvp);  /* row 7-10 */
    build_view_draw(sp, mvp);    /* row 9-12 */
    survive_fish_draw(sp, mvp);  /* sto- */
    survive_play_draw(sp, mvp);  /* PLAY-2 */
    creature_draw(cs, sp->cam, mvp); /* OPT-5 */
    blob_shadows_draw(cs, sp->world, sp->cam, mvp); /* LIGHT-12 */
    s_verts = gpu_frame_mem(&s_verts_mem, DROPPED_FACES_MAX * MESH_QUAD_VERTS * sizeof *s_verts);
    for (i = n = 0; s_verts && i < PACK_SPOTS; i++) {
        PackedVertex *v = s_verts + n * MESH_QUAD_VERTS;
        PackSpot s;
        int f;

        pack_spot(&s, sp->cam->x, sp->cam->y, sp->cam->z, i);
        f = dropped_pack(&s_sw->dropped, sp->cam, &s, v);
        gpu_draw_spot(v, f, &s, mvp);
        n += f;
    }
    if (n > 0) /* only the vertices written this frame */
        GSPGPU_FlushDataCache(s_verts, n * MESH_QUAD_VERTS * sizeof *s_verts);
    if (mine_stage(&s_sw->mine) < 0)
        return;
    s_crack_verts = gpu_frame_mem(&s_crack_verts_mem, MESH_BLOCK_VERTS * sizeof *s_crack_verts);
    n = s_crack_verts ? mine_crack_build(&s_sw->mine, crack_light(sp->world), s_crack_verts) : 0;
    if (n > 0) {
        GSPGPU_FlushDataCache(s_crack_verts, n * sizeof *s_crack_verts);
        gpu_draw(s_crack_verts, n, mvp);
    }
}

void survive_draw_exit(void)
{
    gpu_frame_mem_free(&s_verts_mem);
    s_verts = NULL;
    gpu_frame_mem_free(&s_crack_verts_mem);
    s_crack_verts = NULL;
}
