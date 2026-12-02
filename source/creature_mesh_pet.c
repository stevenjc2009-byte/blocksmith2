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

/* The collar, round the neck where the body meets the head: a wolf's
 * standing and sitting, a cat's. */
static const Part k_collar[4] = {
    { { 0.14f, 0.45f, -0.19f }, { 0.22f, 0.68f, 0.19f }, COL_ALL },
    { { -0.02f, 0.54f, -0.19f }, { 0.08f, 0.68f, 0.19f }, COL_ALL },
    { { 0.08f, 0.28f, -0.13f }, { 0.14f, 0.46f, 0.13f }, COL_ALL },
    { { -0.02f, 0.40f, -0.13f }, { 0.06f, 0.50f, 0.13f }, COL_ALL },
};

const MeshPart *creature_model_parts_pet(int model, int *n)
{
    static const Part *const k_body[4] = { k_wolf, k_wolf_sit, k_cat, k_cat_sit };

    if (model >= CREATURE_MODEL_COLLAR) {
        *n = 1;
        return &k_collar[model - CREATURE_MODEL_COLLAR];
    }
    *n = model >= CREATURE_MODEL_CAT ? CREATURE_CAT_PARTS : CREATURE_WOLF_PARTS;
    return k_body[model - CREATURE_MODEL_WOLF];
}

int creature_pieces_pet(const Creature *c, CreaturePiece out[CREATURE_PIECES_MAX])
{
    int pose = (c->kind == CREATURE_CAT ? 2 : 0) + (pet_sitting(c) ? 1 : 0);

    out[0].model = CREATURE_MODEL_WOLF + pose;
    out[0].tint[0] = out[0].tint[1] = out[0].tint[2] = 1.0f;
    if (!pet_tamed(c))
        return 1;
    out[1].model = CREATURE_MODEL_COLLAR + pose; /* in the colour of the dye its number says */
    dye_tint(ITEM_DYE_WHITE + (c->collar & 15), out[1].tint);
    return 2;
}
