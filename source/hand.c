#include <3ds.h>
#include <math.h>

#include "blk.h"
#include "block.h"
#include "cane.h"
#include "gpu.h"
#include "hand.h"
#include "door.h"
#include "held.h"
#include "light.h"
#include "meshes.h"
#include "particles.h"
#include "place.h"
#include "rail.h"
#include "raycast.h"
#include "shape.h"
#include "shape_world.h"

static Particles s_bits;
static Held s_held;
static bool s_started;
/* The bits' and the held block's vertices, in linear memory for the GPU.
 * Written each frame before their draw: the last frame's gpu_frame_end()
 * has waited for the GPU, so it is no longer reading them. Made on first
 * use; with no memory for them nothing is drawn but breaking still works. */
static MeshVertex *s_bit_verts;  /* PARTICLES_VERTS_MAX */
static MeshVertex *s_held_verts; /* HELD_VERTS_MAX */
/* The held block's torch light, and what it was worked out for. */
static float s_lit;
static int s_lit_at[3];
static unsigned s_lit_torch_edits;
static float s_lit_age = HAND_LIGHT_REFRESH; /* past the refresh: work it out */

static void start(void)
{
    if (s_started)
        return;
    particles_init(&s_bits);
    held_init(&s_held);
    s_started = true;
}

bool hand_looked_at(const World *w, const Camera *cam, RayHit *hit)
{
    float f[3];

    camera_forward(cam, f);
    return raycast(w, cam->x, cam->y, cam->z, f[0], f[1], f[2], RAY_REACH, hit);
}

bool hand_break(World *w, const Camera *cam, HandBroke *broke)
{
    RayHit hit;
    int b, above, above_n, hung, f;
    float t;

    start();
    broke->block = BLOCK_AIR;
    broke->above = BLOCK_AIR;
    broke->above_n = 0;
    broke->hung = 0;
    broke->state = 0;
    held_swing(&s_held);
    if (!hand_looked_at(w, cam, &hit))
        return true;
    b = world_get(w, hit.x, hit.y, hit.z);
    above = world_get(w, hit.x, hit.y + 1, hit.z);
    above_n = above == BLOCK_SUGAR_CANE ? cane_stalk(w, hit.x, hit.y + 1, hit.z) : 1; /* itm- */
    hung = world_hung(w, hit.x, hit.y, hit.z);
    broke->state = world_shape_state(w, hit.x, hit.y, hit.z); /* fxs- */
    if (!world_break(w, hit.x, hit.y, hit.z))
        return true;
    broke->block = b;
    broke->x = hit.x;
    broke->y = hit.y;
    broke->z = hit.z;
    t = light_world_t(w, hit.x, hit.y, hit.z); /* overnight 11-30: torch and sky */
    particles_burst(&s_bits, hit.x, hit.y, hit.z, b, block_emits_light(b) ? 1.0f : t);
    if ((above == BLOCK_TORCH || above == BLOCK_LANTERN || block_is_plant(above) || block_is_rail(above) || /* rails: row 6-06 */
         (block_is_door(above) && !block_door_upper(above))) &&
        world_get(w, hit.x, hit.y + 1, hit.z) != above) { /* a door stood on it: row 5-10 */
        particles_burst(&s_bits, hit.x, hit.y + 1, hit.z, above, block_emits_light(above) ? 1.0f : t);
        broke->above = above;
        broke->above_n = above_n;
    }
    for (f = 0; f < FACE_COUNT; f++) { /* row 5-10: the ladders that fell (dye-: and cocoa pods) */
        int lx = hit.x + block_face_dx(f), lz = hit.z + block_face_dz(f);
        bool pod = (hung >> WORLD_HUNG_COCOA >> f) & 1;

        if ((hung & ((1 | 1 << WORLD_HUNG_COCOA) << f)) && world_get(w, lx, hit.y, lz) == BLOCK_AIR) {
            particles_burst(&s_bits, lx, hit.y, lz, pod ? block_cocoa_facing(f) : block_ladder_facing(f), t);
            broke->hung |= hung & ((1 | 1 << WORLD_HUNG_COCOA | 1 << WORLD_HUNG_RIPE) << f);
        }
    }
    s_lit_age = HAND_LIGHT_REFRESH;
    return meshes_rebuild_around(w, hit.x, hit.y, hit.z);
}

void hand_splash(const World *w, float x, float y, float z)
{
    int bx = (int)floorf(x), by = (int)floorf(y), bz = (int)floorf(z);

    particles_splash(&s_bits, x, y, z, light_world_t(w, bx, by, bz)); /* overnight 11-30: torch and sky */
}

void hand_ink(const World *w, float x, float y, float z)
{
    particles_ink(&s_bits, x, y, z, light_world_t(w, (int)floorf(x), (int)floorf(y), (int)floorf(z)));
}

void hand_dig(void)
{
    start();
    if (s_held.swing <= 0.0f)
        held_swing(&s_held);
}

bool hand_place(World *w, const Camera *cam, const Player *player, int b, bool *placed, int at[3])
{
    RayHit hit;
    int x, y, z;

    start();
    held_swing(&s_held);
    *placed = false;
    if (!hand_looked_at(w, cam, &hit) ||
        !(shape_kind(b) != SHAPE_NONE ? shape_place(w, player, cam, &hit, b, &x, &y, &z) /* shp- */
                                      : place_block(w, player, &hit, block_turned(b, cam->yaw), &x, &y, &z)))
        return true; /* row 5-09: a chest faces the player */
    if (block_is_rail(b)) /* row 6-06: it joins the rails round it, and they it */
        rail_lay(w, x, y, z, cam->yaw);
    *placed = true;
    at[0] = x;
    at[1] = y;
    at[2] = z;
    s_lit_age = HAND_LIGHT_REFRESH;
    return meshes_rebuild_around(w, x, y, z);
}

bool hand_door(World *w, const Player *player, int x, int y, int z)
{
    start();
    held_swing(&s_held);
    if (!door_toggle(w, player, x, y, z) && !shape_toggle(w, player, x, y, z)) /* shp-: a trapdoor, a gate */
        return true;
    return meshes_rebuild_around(w, x, y, z);
}

bool hand_farm(const World *w, int x, int y, int z)
{
    start();
    held_swing(&s_held);
    return meshes_rebuild_around(w, x, y, z);
}

void hand_step(const World *w, float dt)
{
    start();
    held_step(&s_held, dt);
    particles_step(&s_bits, w, dt);
    s_lit_age += dt;
}

/* The held block's torch light: the light of the eye's cell. */
static float eye_light(const World *w, const Camera *cam)
{
    int x = (int)floorf(cam->x), y = (int)floorf(cam->y), z = (int)floorf(cam->z);

    if (s_lit_age >= HAND_LIGHT_REFRESH || w->torch_edits != s_lit_torch_edits ||
        x != s_lit_at[0] || y != s_lit_at[1] || z != s_lit_at[2]) {
        s_lit = light_world_t(w, x, y, z); /* overnight 11-30: torch and sky */
        s_lit_at[0] = x;
        s_lit_at[1] = y;
        s_lit_at[2] = z;
        s_lit_torch_edits = w->torch_edits;
        s_lit_age = 0.0f;
    }
    return s_lit;
}

void hand_draw_bits(const Camera *cam, const Mat4 *mvp)
{
    int n;

    start();
    if (!s_bit_verts)
        s_bit_verts = linearAlloc(PARTICLES_VERTS_MAX * sizeof *s_bit_verts);
    if (s_bit_verts) {
        n = particles_build(&s_bits, cam, s_bit_verts);
        if (n > 0) { /* only the vertices written this frame */
            GSPGPU_FlushDataCache(s_bit_verts, n * sizeof *s_bit_verts);
            gpu_draw(s_bit_verts, n, mvp);
        }
    }
}

void hand_draw_held(const World *w, const Camera *cam, const Mat4 *proj, int held)
{
    Mat4 place, m;
    int n;

    start();
    if (!s_held_verts)
        s_held_verts = linearAlloc(HELD_VERTS_MAX * sizeof *s_held_verts);
    if (s_held_verts) {
        n = held_build(held, eye_light(w, cam), s_held_verts);
        if (n > 0) {
            GSPGPU_FlushDataCache(s_held_verts, n * sizeof *s_held_verts);
            if (held_flat(held)) /* row 9-05: an item is a flat model */
                held_place_flat(&place, &s_held);
            else
                held_place(&place, &s_held);
            mat4_mul(&m, proj, &place);
            gpu_set_fog(0.0f, 0.0f, 0.0f, 0.0f); /* its place is not in the world */
            gpu_draw_front(s_held_verts, n, &m);
        }
    }
}

float hand_light(const World *w, const Camera *cam)
{
    return eye_light(w, cam);
}

float hand_swing(void)
{
    return held_dip(&s_held);
}

void hand_exit(void)
{
    if (s_bit_verts)
        linearFree(s_bit_verts);
    if (s_held_verts)
        linearFree(s_held_verts);
    s_bit_verts = s_held_verts = NULL;
}
