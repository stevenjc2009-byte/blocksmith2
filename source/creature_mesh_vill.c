#include <math.h>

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

int creature_mesh_vill(MeshVertex out[CREATURE_VERTS_MAX], const Creature *c)
{
    float cs = cosf(c->yaw), sn = sinf(c->yaw), t = c->t < 0.0f ? 0.0f : c->t, tint[3], dark[3];
    bool hurt = c->hurt > 0.0f;
    int k, n = 0;

    vill_job_tint(c->collar, tint);
    for (k = 0; k < 3; k++)
        dark[k] = tint[k] * 0.6f;
    for (k = 0; k < 3; k++) {
        n += mesh_part_box_tint(out + n, &k_robe[k], c->x, c->y, c->z, cs, sn, t, hurt, tint);
        n += mesh_part_box_tint(out + n, &k_dark[k], c->x, c->y, c->z, cs, sn, t, hurt, dark);
        n += mesh_part_box(out + n, &k_bare[k], c->x, c->y, c->z, cs, sn, t, hurt);
    }
    return n;
}
