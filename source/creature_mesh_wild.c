#include "blocktex.h"
#include "creature_mesh.h"

/* WORLD-5: what a horse (and its saddle), a rabbit and a fish look like
 * (creature_mesh.h): boxes in the animal's own frame, front along +x,
 * white wool tinted to its colour, drawn in code. */

typedef MeshPart Part;

#define WL TILE_WOOL_WHITE
#define WL_ALL { WL, WL, WL, WL, WL, WL }
#define BOX(x0, y0, z0, x1, y1, z1) { { (x0), (y0), (z0) }, { (x1), (y1), (z1) }, WL_ALL }

/* A horse: a long body high on four legs, a neck up to a long head. */
static const Part k_horse[CREATURE_HORSE_PARTS] = {
    BOX(-0.55f, 0.75f, -0.28f, 0.45f, 1.25f, 0.28f),
    BOX(0.35f, 1.05f, -0.14f, 0.65f, 1.55f, 0.14f),
    BOX(0.55f, 1.35f, -0.13f, 0.95f, 1.65f, 0.13f),
    BOX(0.22f, 0.00f, -0.26f, 0.38f, 0.75f, -0.10f),
    BOX(0.22f, 0.00f, 0.10f, 0.38f, 0.75f, 0.26f),
    BOX(-0.50f, 0.00f, -0.26f, -0.34f, 0.75f, -0.10f),
    BOX(-0.50f, 0.00f, 0.10f, -0.34f, 0.75f, 0.26f),
};

/* Its saddle: a seat on its back, a strap down each side. */
static const Part k_saddle[CREATURE_SADDLE_PARTS] = {
    BOX(-0.25f, 1.25f, -0.30f, 0.20f, 1.33f, 0.30f),
    BOX(-0.04f, 0.85f, -0.30f, 0.04f, 1.25f, -0.28f),
    BOX(-0.04f, 0.85f, 0.28f, 0.04f, 1.25f, 0.30f),
};

/* A rabbit: a small body low down, a head with two tall ears, a tail. */
static const Part k_rabbit[CREATURE_RABBIT_PARTS] = {
    BOX(-0.15f, 0.00f, -0.11f, 0.12f, 0.28f, 0.11f),
    BOX(0.08f, 0.18f, -0.08f, 0.24f, 0.36f, 0.08f),
    BOX(0.10f, 0.36f, -0.06f, 0.14f, 0.50f, -0.02f),
    BOX(0.10f, 0.36f, 0.02f, 0.14f, 0.50f, 0.06f),
    BOX(-0.20f, 0.15f, -0.03f, -0.15f, 0.22f, 0.03f),
};

/* A fish: a flat body, a tail fin behind, a fin on top. */
static const Part k_fish[CREATURE_FISH_PARTS] = {
    BOX(-0.18f, 0.05f, -0.05f, 0.14f, 0.25f, 0.05f),
    BOX(-0.28f, 0.02f, -0.01f, -0.18f, 0.28f, 0.01f),
    BOX(-0.08f, 0.25f, -0.01f, 0.06f, 0.30f, 0.01f),
};

static const float k_horse_tint[3] = { 0.55f, 0.38f, 0.25f };
static const float k_saddle_tint[3] = { 0.35f, 0.20f, 0.10f };
static const float k_rabbit_tint[3] = { 0.62f, 0.52f, 0.42f };
static const float k_fish_tint[3] = { 0.65f, 0.55f, 0.40f };

const MeshPart *creature_model_parts_wild(int model, int *n)
{
    switch (model) {
    case CREATURE_MODEL_HORSE:  *n = CREATURE_HORSE_PARTS; return k_horse;
    case CREATURE_MODEL_SADDLE: *n = CREATURE_SADDLE_PARTS; return k_saddle;
    case CREATURE_MODEL_RABBIT: *n = CREATURE_RABBIT_PARTS; return k_rabbit;
    default:                    *n = CREATURE_FISH_PARTS; return k_fish;
    }
}

static void put(CreaturePiece *p, int model, const float *tint)
{
    p->model = model;
    p->tint[0] = tint[0];
    p->tint[1] = tint[1];
    p->tint[2] = tint[2];
}

int creature_pieces_wild(const Creature *c, CreaturePiece out[CREATURE_PIECES_MAX])
{
    switch (c->kind) {
    case CREATURE_HORSE:
        put(&out[0], CREATURE_MODEL_HORSE, k_horse_tint);
        if (!c->saddled)
            return 1;
        put(&out[1], CREATURE_MODEL_SADDLE, k_saddle_tint);
        return 2;
    case CREATURE_RABBIT:
        put(&out[0], CREATURE_MODEL_RABBIT, k_rabbit_tint);
        return 1;
    case CREATURE_FISH:
        put(&out[0], CREATURE_MODEL_FISH, k_fish_tint);
        return 1;
    default:
        return 0;
    }
}
