#include <math.h>

#include "blocktex.h"
#include "chunk.h"
#include "light.h"
#include "ride.h"
#include "vehicle_mesh.h"

/* What boats and minecarts look like (row 6-06c, vehicle_mesh.h). Their
 * boxes are laid out as an animal's: front along +x, sides along z. */

#define WOOD TILE_PLANKS
#define ALL_WOOD { WOOD, WOOD, WOOD, WOOD, WOOD, WOOD }
#define METAL TILE_CART_SIDE
#define ALL_METAL { METAL, METAL, METAL, METAL, METAL, METAL }

/* A boat, VEHICLE_BOAT_HALF (0.6) each way and VEHICLE_BOAT_HIGH (0.6)
 * high at most. */
static const MeshPart k_boat[VEHICLE_BOAT_PARTS] = {
    { { -0.60f, 0.00f, -0.60f }, { 0.60f, 0.10f, 0.60f }, ALL_WOOD },  /* floor */
    { { -0.60f, 0.10f, -0.60f }, { 0.60f, 0.50f, -0.50f }, ALL_WOOD }, /* left wall */
    { { -0.60f, 0.10f, 0.50f }, { 0.60f, 0.50f, 0.60f }, ALL_WOOD },   /* right wall */
    { { 0.50f, 0.10f, -0.50f }, { 0.60f, 0.55f, 0.50f }, ALL_WOOD },   /* bow, a little higher */
    { { -0.60f, 0.10f, -0.50f }, { -0.50f, 0.50f, 0.50f }, ALL_WOOD }, /* stern */
    { { -0.12f, 0.28f, -0.50f }, { 0.12f, 0.36f, 0.50f }, ALL_WOOD },  /* seat */
};

/* A minecart, VEHICLE_CART_HALF (0.45) each way and VEHICLE_CART_HIGH
 * (0.7) high at most. */
static const MeshPart k_cart[VEHICLE_CART_PARTS] = {
    { { -0.45f, 0.12f, -0.40f }, { 0.45f, 0.20f, 0.40f }, ALL_METAL },  /* floor */
    { { -0.45f, 0.12f, -0.45f }, { 0.45f, 0.70f, -0.39f }, ALL_METAL }, /* left wall */
    { { -0.45f, 0.12f, 0.39f }, { 0.45f, 0.70f, 0.45f }, ALL_METAL },   /* right wall */
    { { 0.39f, 0.20f, -0.39f }, { 0.45f, 0.70f, 0.39f }, ALL_METAL },   /* front */
    { { -0.45f, 0.20f, -0.39f }, { -0.39f, 0.70f, 0.39f }, ALL_METAL }, /* back */
    { { 0.18f, 0.00f, -0.40f }, { 0.34f, 0.14f, -0.30f }, ALL_METAL },  /* wheels */
    { { 0.18f, 0.00f, 0.30f }, { 0.34f, 0.14f, 0.40f }, ALL_METAL },
    { { -0.34f, 0.00f, -0.40f }, { -0.18f, 0.14f, -0.30f }, ALL_METAL },
    { { -0.34f, 0.00f, 0.30f }, { -0.18f, 0.14f, 0.40f }, ALL_METAL },
};

static int cell(float v)
{
    return (int)floorf(v);
}

void vehicles_relight(Vehicles *vs, const World *w)
{
    static int s_turn; /* the one whose light is worked out again anyway */
    int i;

    s_turn = (s_turn + 1) % VEHICLE_MAX;
    for (i = 0; i < VEHICLE_MAX; i++) {
        Vehicle *v = &vs->v[i];
        int x = cell(v->x), y = cell(v->y + 0.01f), z = cell(v->z);

        if (v->kind == VEHICLE_NONE ||
            (i != s_turn && v->light >= 0.0f && v->lit_edits == w->torch_edits && v->lit_at[0] == x &&
             v->lit_at[1] == y && v->lit_at[2] == z) ||
            !world_chunk(w, block_to_chunk(x), block_to_chunk(z)))
            continue;
        v->lit_at[0] = x;
        v->lit_at[1] = y;
        v->lit_at[2] = z;
        v->light = light_world_t(w, x, y, z); /* overnight 11-30: torch and sky */
        v->lit_edits = w->torch_edits;
    }
}

int vehicle_mesh(MeshVertex out[VEHICLE_VERTS_MAX], const Vehicle *v)
{
    /* Its yaw is the camera's (0 faces -z); its boxes' front is +x, so
     * turn +x to (sin yaw, -cos yaw). */
    float cs = sinf(v->yaw), sn = -cosf(v->yaw), t = v->light < 0.0f ? 0.0f : v->light;
    bool hurt = v->hits > 0 && v->since_hit < RIDE_HURT_TIME;
    const MeshPart *part = v->kind == VEHICLE_BOAT ? k_boat : k_cart;
    int k, n = 0, parts = v->kind == VEHICLE_BOAT ? VEHICLE_BOAT_PARTS : VEHICLE_CART_PARTS;

    if (v->kind != VEHICLE_BOAT && v->kind != VEHICLE_CART)
        return 0;
    for (k = 0; k < parts; k++)
        n += mesh_part_box(out + n, &part[k], v->x, v->y, v->z, cs, sn, t, hurt);
    return n;
}

int vehicles_build(const Vehicles *vs, const Camera *cam, MeshVertex out[VEHICLES_VERTS_MAX])
{
    int pick[VEHICLE_DRAWN_MAX], picked = 0, k, j, n = 0;
    float dist[VEHICLE_DRAWN_MAX], f[3];

    camera_forward(cam, f);
    for (k = 0; k < VEHICLE_MAX; k++) {
        const Vehicle *v = &vs->v[k];
        float dx = v->x - cam->x, dy = v->y - cam->y, dz = v->z - cam->z;
        float d = dx * dx + dy * dy + dz * dz;

        if (v->kind == VEHICLE_NONE || d > VEHICLE_DRAW_RANGE * VEHICLE_DRAW_RANGE ||
            dx * f[0] + dy * f[1] + dz * f[2] < -VEHICLE_DRAW_BEHIND)
            continue;
        if (picked == VEHICLE_DRAWN_MAX && d >= dist[picked - 1])
            continue;
        /* Into the nearest-first list, the farthest falling off a full one. */
        j = picked < VEHICLE_DRAWN_MAX ? picked++ : picked - 1;
        for (; j > 0 && dist[j - 1] > d; j--) {
            dist[j] = dist[j - 1];
            pick[j] = pick[j - 1];
        }
        dist[j] = d;
        pick[j] = k;
    }
    for (k = 0; k < picked; k++)
        n += vehicle_mesh(out + n, &vs->v[pick[k]]);
    return n;
}
