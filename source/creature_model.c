#include <math.h>

#include "breed.h"
#include "creature_model.h"

/* OPT-5 (12-02): the animals' models (creature_model.h). */

/* The first face of each model in the buffer; [CREATURE_MODELS] the end. */
static int s_first[CREATURE_MODELS + 1];

/* One box as it stands at the origin, unturned, its shade alone as colour. */
static void pack_box(const MeshPart *p, PackedVertex *out)
{
    MeshVertex m[MESH_BLOCK_VERTS];
    int face, k;

    mesh_part_box(m, p, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, false);
    mesh_pack(m, MESH_BLOCK_VERTS, 0.0f, 0.0f, out);
    for (face = 0; face < FACE_COUNT; face++)
        for (k = 0; k < MESH_QUAD_VERTS; k++, out++) {
            const MeshVertex *v = &m[face * MESH_FACE_VERTS + (k == 3 ? 5 : k)]; /* 0 1 2 0 2 3 */

            out->x = (int16_t)lrintf(v->x * CREATURE_MODEL_POS);
            out->y = (int16_t)lrintf(v->y * CREATURE_MODEL_POS);
            out->z = (int16_t)lrintf(v->z * CREATURE_MODEL_POS);
            out->t = 1; /* times the draw's own */
        }
}

void creature_models_build(PackedVertex out[CREATURE_MODEL_VERTS])
{
    int model, k, n, at = 0;

    for (model = 0; model < CREATURE_MODELS; model++) {
        const MeshPart *p = creature_model_parts(model, &n);

        s_first[model] = at;
        for (k = 0; k < n; k++, at += FACE_COUNT)
            pack_box(&p[k], out + at * MESH_QUAD_VERTS);
    }
    s_first[CREATURE_MODELS] = at;
}

int creature_draws(const Creature *c, CreatureDraw out[CREATURE_PIECES_MAX])
{
    CreaturePiece piece[CREATURE_PIECES_MAX];
    int n = creature_pieces(c, piece), k;
    float cs = cosf(c->yaw), sn = sinf(c->yaw), keep = c->hurt > 0.0f ? CREATURE_HURT_TINT : 1.0f;

    for (k = 0; k < n; k++) {
        CreatureDraw *d = &out[k];

        d->first = s_first[piece[k].model];
        d->faces = s_first[piece[k].model + 1] - d->first;
        d->at.step = breed_scale(c) / CREATURE_MODEL_POS; /* PLAY-6: a baby half the size */
        d->at.at[0] = c->x;
        d->at.at[1] = c->y;
        d->at.at[2] = c->z;
        d->at.cs = cs;
        d->at.sn = sn;
        d->at.t = c->t < 0.0f ? 0.0f : c->t;
        d->at.tint[0] = piece[k].tint[0];
        d->at.tint[1] = piece[k].tint[1] * keep;
        d->at.tint[2] = piece[k].tint[2] * keep;
    }
    return n;
}

int creatures_draw_list(const Creatures *cs, const Camera *cam, CreatureDraw out[CREATURE_DRAWS_MAX])
{
    int pick[CREATURE_DRAWN_MAX], picked = creatures_pick(cs, cam, pick), k, n = 0;

    for (k = 0; k < picked; k++)
        n += creature_draws(&cs->c[pick[k]], out + n);
    return n;
}
