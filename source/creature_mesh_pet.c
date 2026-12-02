#include <math.h>

#include "blocktex.h"
#include "creature_mesh.h"
#include "dye.h"
#include "item.h"
#include "pet.h"

/* What a wolf and a cat look like, standing and sitting (pets-,
 * creature_mesh.h): boxes in the animals' own frame, front along +x, and a
 * tinted collar round a tamed one's neck. */

typedef MeshPart Part;

#define WF TILE_WOLF_FUR
#define WFACE TILE_WOLF_FACE
#define WF_ALL { WF, WF, WF, WF, WF, WF }
#define CF TILE_CAT_FUR
#define CFACE TILE_CAT_FACE
#define CF_ALL { CF, CF, CF, CF, CF, CF }
#define COL_ALL { TILE_COLLAR, TILE_COLLAR, TILE_COLLAR, TILE_COLLAR, TILE_COLLAR, TILE_COLLAR }

/* A wolf standing: a long body on four legs, a head in front (the face
 * is its front, snout drawn in it), two ears, a tail out behind. */
static const Part k_wolf[CREATURE_WOLF_PARTS] = {
    { { -0.35f, 0.35f, -0.17f }, { 0.20f, 0.67f, 0.17f }, WF_ALL },
    { { 0.20f, 0.50f, -0.15f }, { 0.50f, 0.80f, 0.15f }, { WFACE, WF, WF, WF, WF, WF } },
    { { 0.28f, 0.80f, -0.15f }, { 0.34f, 0.90f, -0.08f }, WF_ALL },
    { { 0.28f, 0.80f, 0.08f }, { 0.34f, 0.90f, 0.15f }, WF_ALL },
    { { 0.06f, 0.00f, -0.15f }, { 0.20f, 0.35f, -0.03f }, WF_ALL },
    { { 0.06f, 0.00f, 0.03f }, { 0.20f, 0.35f, 0.15f }, WF_ALL },
    { { -0.35f, 0.00f, -0.15f }, { -0.21f, 0.35f, -0.03f }, WF_ALL },
    { { -0.35f, 0.00f, 0.03f }, { -0.21f, 0.35f, 0.15f }, WF_ALL },
    { { -0.57f, 0.42f, -0.04f }, { -0.35f, 0.54f, 0.04f }, WF_ALL },
};

/* Sitting: the body upright on its haunches, the front legs straight down. */
static const Part k_wolf_sit[CREATURE_WOLF_PARTS] = {
    { { -0.32f, 0.18f, -0.17f }, { 0.02f, 0.62f, 0.17f }, WF_ALL },
    { { 0.02f, 0.62f, -0.15f }, { 0.32f, 0.92f, 0.15f }, { WFACE, WF, WF, WF, WF, WF } },
    { { 0.10f, 0.92f, -0.15f }, { 0.16f, 1.02f, -0.08f }, WF_ALL },
    { { 0.10f, 0.92f, 0.08f }, { 0.16f, 1.02f, 0.15f }, WF_ALL },
    { { 0.02f, 0.00f, -0.16f }, { 0.16f, 0.50f, -0.04f }, WF_ALL },
    { { 0.02f, 0.00f, 0.04f }, { 0.16f, 0.50f, 0.16f }, WF_ALL },
    { { -0.34f, 0.00f, -0.22f }, { -0.10f, 0.18f, -0.08f }, WF_ALL },
    { { -0.34f, 0.00f, 0.08f }, { -0.10f, 0.18f, 0.22f }, WF_ALL },
    { { -0.58f, 0.00f, -0.04f }, { -0.32f, 0.08f, 0.04f }, WF_ALL },
};

/* A cat standing: a small body on four short legs, a round head, two ears,
 * a long tail. */
static const Part k_cat[CREATURE_CAT_PARTS] = {
    { { -0.30f, 0.22f, -0.10f }, { 0.12f, 0.42f, 0.10f }, CF_ALL },
    { { 0.12f, 0.30f, -0.11f }, { 0.34f, 0.52f, 0.11f }, { CFACE, CF, CF, CF, CF, CF } },
    { { 0.20f, 0.52f, -0.10f }, { 0.26f, 0.60f, -0.04f }, CF_ALL },
    { { 0.20f, 0.52f, 0.04f }, { 0.26f, 0.60f, 0.10f }, CF_ALL },
    { { 0.04f, 0.00f, -0.10f }, { 0.12f, 0.22f, -0.02f }, CF_ALL },
    { { 0.04f, 0.00f, 0.02f }, { 0.12f, 0.22f, 0.10f }, CF_ALL },
    { { -0.30f, 0.00f, -0.10f }, { -0.22f, 0.22f, -0.02f }, CF_ALL },
    { { -0.30f, 0.00f, 0.02f }, { -0.22f, 0.22f, 0.10f }, CF_ALL },
    { { -0.58f, 0.34f, -0.03f }, { -0.30f, 0.40f, 0.03f }, CF_ALL },
};

static const Part k_cat_sit[CREATURE_CAT_PARTS] = {
    { { -0.22f, 0.10f, -0.11f }, { 0.04f, 0.46f, 0.11f }, CF_ALL },
    { { 0.04f, 0.46f, -0.11f }, { 0.26f, 0.68f, 0.11f }, { CFACE, CF, CF, CF, CF, CF } },
    { { 0.12f, 0.68f, -0.10f }, { 0.18f, 0.76f, -0.04f }, CF_ALL },
    { { 0.12f, 0.68f, 0.04f }, { 0.18f, 0.76f, 0.10f }, CF_ALL },
    { { 0.02f, 0.00f, -0.10f }, { 0.10f, 0.30f, -0.02f }, CF_ALL },
    { { 0.02f, 0.00f, 0.02f }, { 0.10f, 0.30f, 0.10f }, CF_ALL },
    { { -0.26f, 0.00f, -0.16f }, { -0.08f, 0.10f, -0.08f }, CF_ALL },
    { { -0.26f, 0.00f, 0.08f }, { -0.08f, 0.10f, 0.16f }, CF_ALL },
    { { -0.52f, 0.00f, -0.03f }, { -0.22f, 0.06f, 0.03f }, CF_ALL },
};

/* The collar, round the neck where the body meets the head. */
static const Part k_collar = { { 0.14f, 0.45f, -0.19f }, { 0.22f, 0.68f, 0.19f }, COL_ALL };
static const Part k_collar_sit = { { -0.02f, 0.54f, -0.19f }, { 0.08f, 0.68f, 0.19f }, COL_ALL };
static const Part k_collar_cat = { { 0.08f, 0.28f, -0.13f }, { 0.14f, 0.46f, 0.13f }, COL_ALL };
static const Part k_collar_cat_sit = { { -0.02f, 0.40f, -0.13f }, { 0.06f, 0.50f, 0.13f }, COL_ALL };

int creature_mesh_pet(MeshVertex out[CREATURE_VERTS_MAX], const Creature *c)
{
    float cs = cosf(c->yaw), sn = sinf(c->yaw), t = c->t < 0.0f ? 0.0f : c->t, tint[3];
    bool hurt = c->hurt > 0.0f, wolf = c->kind == CREATURE_WOLF, sit = pet_sitting(c);
    const Part *parts = wolf ? (sit ? k_wolf_sit : k_wolf) : (sit ? k_cat_sit : k_cat);
    int k, n = 0, count = wolf ? CREATURE_WOLF_PARTS : CREATURE_CAT_PARTS;

    for (k = 0; k < count; k++)
        n += mesh_part_box(out + n, &parts[k], c->x, c->y, c->z, cs, sn, t, hurt);
    if (pet_tamed(c)) { /* a collar in the colour of the dye its number says */
        dye_tint(ITEM_DYE_WHITE + (c->collar & 15), tint);
        n += mesh_part_box_tint(out + n, wolf ? (sit ? &k_collar_sit : &k_collar) : (sit ? &k_collar_cat_sit : &k_collar_cat),
                                c->x, c->y, c->z, cs, sn, t, hurt, tint);
    }
    return n;
}
