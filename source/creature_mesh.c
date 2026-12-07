#include <math.h>

#include "block.h"
#include "blocktex.h"
#include "creature_mesh.h"
#include "dye.h"
#include "item.h"

/* What an animal looks like (row 6-01, creature_mesh.h). */

typedef MeshPart Part; /* creature_mesh.h */

#define SKIN TILE_PIG_SKIN
#define LEG TILE_PIG_LEG
#define LEG_TILES { LEG, LEG, SKIN, LEG, LEG, LEG }

/* A pig: a long body on four short legs, a square head at its front, a
 * snout on the head. Its middle (between -0.69 and +0.69 along x) is over
 * its feet. */
static const Part k_pig[CREATURE_PIG_PARTS] = {
    { { -0.69f, 0.30f, -0.30f }, { 0.17f, 0.80f, 0.30f }, { SKIN, SKIN, SKIN, SKIN, SKIN, SKIN } },
    { { 0.17f, 0.40f, -0.25f }, { 0.62f, 0.85f, 0.25f }, { TILE_PIG_FACE, SKIN, SKIN, SKIN, SKIN, SKIN } },
    { { 0.62f, 0.48f, -0.12f }, { 0.69f, 0.64f, 0.12f }, { TILE_PIG_SNOUT, SKIN, SKIN, SKIN, SKIN, SKIN } },
    { { -0.64f, 0.00f, -0.27f }, { -0.44f, 0.30f, -0.07f }, LEG_TILES },
    { { -0.64f, 0.00f, 0.07f }, { -0.44f, 0.30f, 0.27f }, LEG_TILES },
    { { -0.08f, 0.00f, -0.27f }, { 0.12f, 0.30f, -0.07f }, LEG_TILES },
    { { -0.08f, 0.00f, 0.07f }, { 0.12f, 0.30f, 0.27f }, LEG_TILES },
};

#define HIDE TILE_COW_SKIN
#define HOOF TILE_COW_LEG
#define HORN TILE_COW_HORN
#define COW_LEG_TILES { HOOF, HOOF, HIDE, HOOF, HOOF, HOOF }

/* A cow (row 6-01f): a deep body on four long legs, a head at its front
 * a little higher than the body, two short horns on the head. */
static const Part k_cow[CREATURE_COW_PARTS] = {
    { { -0.62f, 0.60f, -0.36f }, { 0.32f, 1.22f, 0.36f }, { HIDE, HIDE, HIDE, HIDE, HIDE, HIDE } },
    { { 0.32f, 0.86f, -0.25f }, { 0.72f, 1.34f, 0.25f }, { TILE_COW_FACE, HIDE, HIDE, HIDE, HIDE, HIDE } },
    { { 0.44f, 1.34f, -0.33f }, { 0.54f, 1.48f, -0.21f }, { HORN, HORN, HORN, HORN, HORN, HORN } },
    { { 0.44f, 1.34f, 0.21f }, { 0.54f, 1.48f, 0.33f }, { HORN, HORN, HORN, HORN, HORN, HORN } },
    { { -0.58f, 0.00f, -0.32f }, { -0.36f, 0.60f, -0.10f }, COW_LEG_TILES },
    { { -0.58f, 0.00f, 0.10f }, { -0.36f, 0.60f, 0.32f }, COW_LEG_TILES },
    { { 0.06f, 0.00f, -0.32f }, { 0.28f, 0.60f, -0.10f }, COW_LEG_TILES },
    { { 0.06f, 0.00f, 0.10f }, { 0.28f, 0.60f, 0.32f }, COW_LEG_TILES },
};

#define WOOL TILE_SHEEP_WOOL
#define SHANK TILE_SHEEP_LEG
#define SHEEP_LEG_TILES { SHANK, SHANK, WOOL, SHANK, SHANK, SHANK }

/* A sheep (row 6-01g): a thick woolly body on four thin legs, a head at
 * its front, its top woolly like the body. */
static const Part k_sheep[CREATURE_SHEEP_PARTS] = {
    { { -0.60f, 0.45f, -0.38f }, { 0.34f, 1.12f, 0.38f }, { WOOL, WOOL, WOOL, WOOL, WOOL, WOOL } },
    { { 0.34f, 0.78f, -0.20f }, { 0.72f, 1.24f, 0.20f },
      { TILE_SHEEP_FACE, TILE_SHEEP_FACE, WOOL, TILE_SHEEP_FACE, TILE_SHEEP_FACE, TILE_SHEEP_FACE } },
    { { -0.54f, 0.00f, -0.28f }, { -0.36f, 0.45f, -0.10f }, SHEEP_LEG_TILES },
    { { -0.54f, 0.00f, 0.10f }, { -0.36f, 0.45f, 0.28f }, SHEEP_LEG_TILES },
    { { 0.08f, 0.00f, -0.28f }, { 0.26f, 0.45f, -0.10f }, SHEEP_LEG_TILES },
    { { 0.08f, 0.00f, 0.10f }, { 0.26f, 0.45f, 0.28f }, SHEEP_LEG_TILES },
};

#define FEATHER TILE_CHICKEN_FEATHER
#define BEAK TILE_CHICKEN_BEAK
#define ALL_FEATHER { FEATHER, FEATHER, FEATHER, FEATHER, FEATHER, FEATHER }
#define ALL_BEAK { BEAK, BEAK, BEAK, BEAK, BEAK, BEAK }

/* A chicken (row 6-01h): a small body on two thin legs, a wing on each
 * side, a head at its front with a beak and a red wattle under it. */
static const Part k_chicken[CREATURE_CHICKEN_PARTS] = {
    { { -0.22f, 0.25f, -0.17f }, { 0.12f, 0.55f, 0.17f }, ALL_FEATHER },
    { { 0.08f, 0.45f, -0.11f }, { 0.30f, 0.70f, 0.11f },
      { TILE_CHICKEN_FACE, FEATHER, FEATHER, FEATHER, FEATHER, FEATHER } },
    { { 0.30f, 0.56f, -0.06f }, { 0.38f, 0.62f, 0.06f }, ALL_BEAK },
    { { 0.30f, 0.47f, -0.03f }, { 0.34f, 0.56f, 0.03f },
      { TILE_CHICKEN_WATTLE, TILE_CHICKEN_WATTLE, TILE_CHICKEN_WATTLE, TILE_CHICKEN_WATTLE,
        TILE_CHICKEN_WATTLE, TILE_CHICKEN_WATTLE } },
    { { -0.18f, 0.30f, -0.23f }, { 0.08f, 0.50f, -0.17f }, ALL_FEATHER },
    { { -0.18f, 0.30f, 0.17f }, { 0.08f, 0.50f, 0.23f }, ALL_FEATHER },
    { { -0.06f, 0.00f, -0.10f }, { 0.00f, 0.25f, -0.04f }, ALL_BEAK },
    { { -0.06f, 0.00f, 0.04f }, { 0.00f, 0.25f, 0.10f }, ALL_BEAK },
};

#define GSKIN TILE_GHOUL_SKIN
#define CLOTH TILE_GHOUL_CLOTH
#define ALL_GSKIN { GSKIN, GSKIN, GSKIN, GSKIN, GSKIN, GSKIN }
#define GHOUL_LEG_TILES { CLOTH, CLOTH, CLOTH, GSKIN, CLOTH, CLOTH }

/* A ghoul (row 6-02): two legs and a body in its tunic, a head with its
 * face in front, two arms held straight out in front at the shoulders. */
static const Part k_ghoul[CREATURE_GHOUL_PARTS] = {
    { { -0.10f, 0.00f, -0.22f }, { 0.10f, 0.85f, -0.03f }, GHOUL_LEG_TILES },
    { { -0.10f, 0.00f, 0.03f }, { 0.10f, 0.85f, 0.22f }, GHOUL_LEG_TILES },
    { { -0.13f, 0.85f, -0.26f }, { 0.13f, 1.48f, 0.26f }, { CLOTH, CLOTH, GSKIN, CLOTH, CLOTH, CLOTH } },
    { { -0.15f, 1.48f, -0.16f }, { 0.15f, 1.86f, 0.16f }, { TILE_GHOUL_FACE, GSKIN, GSKIN, GSKIN, GSKIN, GSKIN } },
    { { -0.06f, 1.28f, -0.38f }, { 0.50f, 1.42f, -0.26f }, ALL_GSKIN },
    { { -0.06f, 1.28f, 0.26f }, { 0.50f, 1.42f, 0.38f }, ALL_GSKIN },
};

#define SHELL TILE_CRAWLER_SHELL
#define CLEG TILE_CRAWLER_LEG
#define ALL_CLEG { CLEG, CLEG, CLEG, CLEG, CLEG, CLEG }

/* A crawler (row 6-02): a low shell body, a head with its face at the
 * front, and three flat legs down each side from the body to the ground. */
static const Part k_crawler[CREATURE_CRAWLER_PARTS] = {
    { { -0.42f, 0.18f, -0.28f }, { 0.20f, 0.52f, 0.28f }, { SHELL, SHELL, SHELL, SHELL, SHELL, SHELL } },
    { { 0.20f, 0.16f, -0.20f }, { 0.44f, 0.44f, 0.20f }, { TILE_CRAWLER_FACE, SHELL, SHELL, SHELL, SHELL, SHELL } },
    { { -0.34f, 0.00f, -0.44f }, { -0.28f, 0.30f, -0.28f }, ALL_CLEG },
    { { -0.34f, 0.00f, 0.28f }, { -0.28f, 0.30f, 0.44f }, ALL_CLEG },
    { { -0.14f, 0.00f, -0.44f }, { -0.08f, 0.30f, -0.28f }, ALL_CLEG },
    { { -0.14f, 0.00f, 0.28f }, { -0.08f, 0.30f, 0.44f }, ALL_CLEG },
    { { 0.06f, 0.00f, -0.44f }, { 0.12f, 0.30f, -0.28f }, ALL_CLEG },
    { { 0.06f, 0.00f, 0.28f }, { 0.12f, 0.30f, 0.44f }, ALL_CLEG },
};

#define INK TILE_CLAY /* sq-: tinted dark blue-grey (k_squid_tint) */
#define ALL_INK { INK, INK, INK, INK, INK, INK }
#define TENTACLE(x0, z0) { { (x0), 0.00f, (z0) }, { (x0) + 0.08f, 0.42f, (z0) + 0.08f }, ALL_INK }

/* A squid (sq-): a tall body over eight tentacles hanging in a ring under
 * it, as Minecraft's; tinted as its dark blue-grey, red, green and blue. */
static const Part k_squid[CREATURE_SQUID_PARTS] = {
    { { -0.30f, 0.42f, -0.30f }, { 0.30f, 0.90f, 0.30f }, ALL_INK },
    TENTACLE(0.16f, -0.04f),
    TENTACLE(-0.24f, -0.04f),
    TENTACLE(-0.04f, 0.16f),
    TENTACLE(-0.04f, -0.24f),
    TENTACLE(0.10f, 0.10f),
    TENTACLE(-0.18f, 0.10f),
    TENTACLE(0.10f, -0.18f),
    TENTACLE(-0.18f, -0.18f),
};
static const float k_squid_tint[3] = { 0.30f, 0.40f, 0.50f };
static const float k_shorn_tint[3] = { 0.95f, 0.72f, 0.66f }; /* PLAY-6: a shorn sheep */
static const float k_brute_tint[3] = { 0.72f, 0.22f, 0.20f }; /* PLAY-10: the underworld's brute */

/* Each kind's boxes, and how many; sq-: and a tint, or NULL. */
static const struct {
    const Part *part;
    int n;
    const float *tint;
} k_kind[CREATURE_KINDS] = {
    { k_pig, CREATURE_PIG_PARTS, NULL },
    { k_cow, CREATURE_COW_PARTS, NULL },
    { k_sheep, CREATURE_SHEEP_PARTS, NULL },
    { k_chicken, CREATURE_CHICKEN_PARTS, NULL },
    { k_ghoul, CREATURE_GHOUL_PARTS, NULL }, /* row 6-02 */
    { k_crawler, CREATURE_CRAWLER_PARTS, NULL },
    { k_squid, CREATURE_SQUID_PARTS, k_squid_tint }, /* sq- */
};

/* Two triangles a face, counter-clockwise from outside: corners 0 1 2 and
 * 0 2 3 (mesh.h's order: bottom-left, bottom-right, top-right, top-left). */
static const unsigned char k_order[MESH_FACE_VERTS] = { 0, 1, 2, 0, 2, 3 };

/* Box p turned by (cs, sn) about the feet's middle at (x, y, z), red when
 * hurt (row 6-01d). Returns MESH_BLOCK_VERTS. Its 8 corners are turned
 * once, not once for each of its 36 vertices (the performance pass of
 * 11-30: the drawn list's building took a third the time). */
int mesh_part_box(MeshVertex *out, const MeshPart *p, float x, float y, float z, float cs, float sn, float t,
                  bool hurt)
{
    return mesh_part_box_tint(out, p, x, y, z, cs, sn, t, hurt, NULL);
}

int mesh_part_box_tint(MeshVertex *out, const MeshPart *p, float x, float y, float z, float cs, float sn,
                       float t, bool hurt, const float *colour)
{
    float at[2][2][2]; /* [x high][z high]: that corner's turned x and z */
    float ys[2] = { y + p->lo[1], y + p->hi[1] };
    float tint = hurt ? CREATURE_HURT_TINT : 1.0f;
    float cr = colour ? colour[0] : 1.0f, cg = colour ? colour[1] : 1.0f, cb = colour ? colour[2] : 1.0f; /* sq- */
    int face, i, a, b;

    for (a = 0; a < 2; a++)
        for (b = 0; b < 2; b++) {
            float qx = a ? p->hi[0] : p->lo[0], qz = b ? p->hi[2] : p->lo[2];

            at[a][b][0] = x + qx * cs - qz * sn;
            at[a][b][1] = z + qx * sn + qz * cs;
        }
    for (face = 0; face < FACE_COUNT; face++) {
        float uv[4], shade = mesh_face_shade(face), red = shade * cr, green = shade * tint * cg;
        float blue = shade * tint * cb;

        blocktex_tile_uv(p->tile[face], uv);
        for (i = 0; i < MESH_FACE_VERTS; i++) {
            int c = k_order[i];
            const signed char *o = mesh_face_corner(face, c);
            const float *q = at[o[0] != 0][o[2] != 0];
            MeshVertex *v = out++;

            v->x = q[0];
            v->y = ys[o[1] != 0];
            v->z = q[1];
            v->u = (c == 1 || c == 2) ? uv[2] : uv[0];
            v->v = (c >= 2) ? uv[3] : uv[1];
            v->r = red;
            v->g = green;
            v->b = blue;
            v->t = t;
        }
    }
    return MESH_BLOCK_VERTS;
}

const MeshPart *creature_model_parts(int model, int *n)
{
    if (model >= CREATURE_MODEL_HORSE) /* WORLD-5 */
        return creature_model_parts_wild(model, n);
    if (model >= CREATURE_MODEL_ROBE)
        return creature_model_parts_vill(model, n);
    if (model >= CREATURE_MODEL_WOLF)
        return creature_model_parts_pet(model, n);
    *n = k_kind[model].n;
    return k_kind[model].part;
}

int creature_pieces(const Creature *c, CreaturePiece out[CREATURE_PIECES_MAX])
{
    int k;

    if (c->kind == CREATURE_WOLF || c->kind == CREATURE_CAT) /* pets- */
        return creature_pieces_pet(c, out);
    if (c->kind == CREATURE_VILLAGER) /* vil- */
        return creature_pieces_vill(c, out);
    if (c->kind > CREATURE_BRUTE) /* WORLD-5 */
        return creature_pieces_wild(c, out);
    if (c->kind == CREATURE_BRUTE) { /* PLAY-10: a ghoul, dark red (and bigger: breed_scale()) */
        out[0].model = CREATURE_GHOUL;
        for (k = 0; k < 3; k++)
            out[0].tint[k] = k_brute_tint[k];
        return 1;
    }
    if (c->kind < 0 || c->kind >= CREATURE_KINDS || k_kind[c->kind].part == NULL)
        return 0;
    out[0].model = c->kind;
    for (k = 0; k < 3; k++)
        out[0].tint[k] = k_kind[c->kind].tint ? k_kind[c->kind].tint[k] : 1.0f;
    if (c->kind == CREATURE_SHEEP && c->farm.shorn) /* PLAY-6: its skin, pinker */
        for (k = 0; k < 3; k++)
            out[0].tint[k] = k_shorn_tint[k];
    else if (c->kind == CREATURE_SHEEP && c->farm.wool != 0) /* its wool's dye */
        dye_tint(ITEM_DYE_WHITE + (c->farm.wool & 15), out[0].tint);
    return 1;
}

int creature_mesh(MeshVertex out[CREATURE_VERTS_MAX], const Creature *c)
{
    float cs = cosf(c->yaw), sn = sinf(c->yaw), t = c->t < 0.0f ? 0.0f : c->t;
    CreaturePiece piece[CREATURE_PIECES_MAX];
    int pieces = creature_pieces(c, piece), i, k, count, n = 0;

    for (i = 0; i < pieces; i++) {
        const MeshPart *p = creature_model_parts(piece[i].model, &count);

        for (k = 0; k < count; k++)
            n += mesh_part_box_tint(out + n, &p[k], c->x, c->y, c->z, cs, sn, t, c->hurt > 0.0f, piece[i].tint);
    }
    return n;
}

int creatures_pick(const Creatures *cs, const Camera *cam, int pick[CREATURE_DRAWN_MAX])
{
    int picked = 0, k, j;
    float dist[CREATURE_DRAWN_MAX], f[3];

    camera_forward(cam, f);
    for (k = 0; k < CREATURE_MAX; k++) {
        const Creature *c = &cs->c[k];
        float dx = c->x - cam->x, dy = c->y - cam->y, dz = c->z - cam->z;
        float d = dx * dx + dy * dy + dz * dz;

        if (!c->live || d > CREATURE_DRAW_RANGE * CREATURE_DRAW_RANGE ||
            dx * f[0] + dy * f[1] + dz * f[2] < -CREATURE_DRAW_BEHIND)
            continue;
        if (picked == CREATURE_DRAWN_MAX && d >= dist[picked - 1])
            continue;
        /* Into the nearest-first list, the farthest falling off a full one. */
        j = picked < CREATURE_DRAWN_MAX ? picked++ : picked - 1;
        for (; j > 0 && dist[j - 1] > d; j--) {
            dist[j] = dist[j - 1];
            pick[j] = pick[j - 1];
        }
        dist[j] = d;
        pick[j] = k;
    }
    return picked;
}

int creatures_build(const Creatures *cs, const Camera *cam, MeshVertex out[CREATURES_VERTS_MAX])
{
    int pick[CREATURE_DRAWN_MAX], picked = creatures_pick(cs, cam, pick), k, n = 0;

    for (k = 0; k < picked; k++)
        n += creature_mesh(out + n, &cs->c[pick[k]]);
    return n;
}
