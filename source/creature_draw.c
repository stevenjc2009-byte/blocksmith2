#include <3ds.h>

#include "creature_draw.h"
#include "creature_model.h"
#include "gpu.h"

/* OPT-5 (12-02): draws the animals and monsters (creature_draw.h). */

static PackedVertex *s_models; /* CREATURE_MODEL_VERTS, linear memory, made on first use */
static CreatureDraw s_draws[CREATURE_DRAWS_MAX];

void creature_draw(const Creatures *cs, const Camera *cam, const Mat4 *mvp)
{
    int n, k;

    if (!s_models) {
        s_models = linearAlloc(CREATURE_MODEL_VERTS * sizeof *s_models);
        if (!s_models)
            return;
        creature_models_build(s_models);
        GSPGPU_FlushDataCache(s_models, CREATURE_MODEL_VERTS * sizeof *s_models);
    }
    n = creatures_draw_list(cs, cam, s_draws);
    for (k = 0; k < n; k++)
        gpu_draw_turned(s_models + s_draws[k].first * MESH_QUAD_VERTS, s_draws[k].faces, &s_draws[k].at, mvp);
}

void creature_draw_exit(void)
{
    if (s_models)
        linearFree(s_models);
    s_models = NULL;
}
