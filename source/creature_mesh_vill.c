#include "blocktex.h"
#include "creature_mesh.h"
#include "vill.h"

/* What a villager looks like (vil- group, creature_mesh.h): boxes in its
 * own frame, front along +x. A long robe and a hat in its job's colour
 * (vill_job_tint()), arms folded in front, a head with a face, hair and a
 * nose. */

typedef MeshPart Part;

#define CL TILE_VILL_CLOTH
#define SK TILE_VILL_SKIN
#define HR TILE_VILL_HAIR
#define CL_ALL { CL, CL, CL, CL, CL, CL }
#define SK_ALL { SK, SK, SK, SK, SK, SK }

/* In the job's colour: the robe (lower and upper), the folded arms' sleeves. */
static const Part k_robe[3] = {
    { { -0.17f, 0.00f, -0.22f }, { 0.17f, 0.75f, 0.22f }, CL_ALL },
    { { -0.15f, 0.75f, -0.24f }, { 0.15f, 1.35f, 0.24f }, CL_ALL },
    { { 0.15f, 0.95f, -0.22f }, { 0.30f, 1.13f, 0.22f }, CL_ALL },
};

/* Darker: the belt and the hat. */
static const Part k_dark[3] = {
    { { -0.18f, 0.72f, -0.25f }, { 0.18f, 0.80f, 0.25f }, CL_ALL },
    { { -0.20f, 1.75f, -0.20f }, { 0.20f, 1.80f, 0.20f }, CL_ALL },
    { { -0.12f, 1.80f, -0.12f }, { 0.12f, 1.90f, 0.12f }, CL_ALL },
};

/* As drawn: the head (face in front, hair on top and behind), the nose,
 * the hands out of the sleeves. */
static const Part k_bare[3] = {
    { { -0.16f, 1.35f, -0.16f }, { 0.16f, 1.75f, 0.16f }, { TILE_VILL_FACE, HR, HR, SK, SK, SK } },
    { { 0.16f, 1.42f, -0.04f }, { 0.24f, 1.56f, 0.04f }, SK_ALL },
    { { 0.24f, 0.98f, -0.08f }, { 0.32f, 1.11f, 0.08f }, SK_ALL },
};

_Static_assert(3 * 3 == CREATURE_VILLAGER_PARTS, "vil-: robe, dark and bare boxes");

const MeshPart *creature_model_parts_vill(int model, int *n)
{
    *n = 3;
    return model == CREATURE_MODEL_ROBE ? k_robe : model == CREATURE_MODEL_DARK ? k_dark : k_bare;
}

int creature_pieces_vill(const Creature *c, CreaturePiece out[CREATURE_PIECES_MAX])
{
    int k;

    vill_job_tint(c->collar, out[0].tint);
    for (k = 0; k < 3; k++) {
        out[k].model = CREATURE_MODEL_ROBE + k;
        out[1].tint[k] = out[0].tint[k] * 0.6f;
        out[2].tint[k] = 1.0f;
    }
    return 3;
}
