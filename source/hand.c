#include <3ds.h>
#include <math.h>

#include "blk.h"
#include "block.h"
#include "cane.h"
#include "circuit.h"
#include "gpu.h"
#include "gpu_pipe.h"
#include "hand.h"
#include "hopper.h"
#include "door.h"
#include "held.h"
#include "heldpose.h"
#include "light.h"
#include "meshes.h"
#include "particles.h"
#include "place.h"
#include "rail.h"
#include "raycast.h"
#include "ripple.h"
#include "shape.h"
#include "shape_world.h"
#include "sfx.h"
#include "sound.h"
#include "specks.h"

static Particles s_bits;
static Ripples s_rip; /* LIGHT-14 */
static Specks s_specks; /* LIGHT-17 */
static Held s_held;
static bool s_started;
/* The bits' and the held block's vertices, in linear memory for the GPU.
 * Written each frame before their draw, into the set no frame the GPU may
 * still draw reads (OPT-3, gpu_pipe.h). Made on first
 * use; with no memory for them nothing is drawn but breaking still works. */
static PackedVertex *s_bit_verts; /* OPT-12: PARTICLES_MAX + SPECKS_MAX faces, both spots */
static FrameMem s_bit_verts_mem; /* OPT-3: two sets with OVERLAP (gpu_pipe.h) */
static MeshVertex *s_held_verts; /* HELD_VERTS_MAX */
static FrameMem s_held_verts_mem; /* OPT-3: two sets with OVERLAP (gpu_pipe.h) */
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
    ripples_init(&s_rip, 14u);
    specks_init(&s_specks);
    held_init(&s_held);
    s_started = true;
}

bool hand_looked_at(const World *w, const Camera *cam, RayHit *hit)
{
    float f[3];

    camera_forward(cam, f);
    return raycast(w, cam->x, cam->y, cam->z, f[0], f[1], f[2], RAY_REACH, hit);
}

bool hand_broke_after(World *w, const HandBroke *br)
{
    int f, x = br->x, y = br->y, z = br->z;
    float t;

    start();
    t = light_world_t(w, x, y, z); /* overnight 11-30: torch and sky */
    particles_burst(&s_bits, x, y, z, br->block, block_emits_light(br->block) ? 1.0f : t);
    if (br->above != BLOCK_AIR)
        particles_burst(&s_bits, x, y + 1, z, br->above, block_emits_light(br->above) ? 1.0f : t);
    for (f = 0; f < FACE_COUNT; f++) { /* row 5-10: the ladders that fell (dye-: and cocoa pods) */
        bool pod = (br->hung >> WORLD_HUNG_COCOA >> f) & 1;

        if (br->hung & ((1 | 1 << WORLD_HUNG_COCOA) << f))
            particles_burst(&s_bits, x + block_face_dx(f), y, z + block_face_dz(f),
                            pod ? block_cocoa_facing(f) : block_ladder_facing(f), t);
    }
    s_lit_age = HAND_LIGHT_REFRESH;
    return meshes_rebuild_cell(w, x, y, z); /* OPT-4 */
}

bool hand_break(World *w, const Camera *cam, HandBroke *broke)
{
    RayHit hit;

    start();
    broke->block = BLOCK_AIR;
    broke->above = BLOCK_AIR;
    broke->above_n = 0;
    broke->hung = 0;
    broke->state = 0;
    held_swing(&s_held);
    if (!hand_looked_at(w, cam, &hit) || !break_cell(w, hit.x, hit.y, hit.z, broke))
        return true;
    return hand_broke_after(w, broke);
}

void hand_splash(const World *w, float x, float y, float z)
{
    int bx = (int)floorf(x), by = (int)floorf(y), bz = (int)floorf(z);

    particles_splash(&s_bits, x, y, z, light_world_t(w, bx, by, bz)); /* overnight 11-30: torch and sky */
}

void hand_rain(const World *w, float strength, float x, float z, float dt)
{
    start();
    ripples_step(&s_rip, &s_bits, w, strength, x, z, dt);
}

void hand_ink(const World *w, float x, float y, float z)
{
    particles_ink(&s_bits, x, y, z, light_world_t(w, (int)floorf(x), (int)floorf(y), (int)floorf(z)));
}

void hand_pet_burst(const World *w, float x, float y, float z, bool ok)
{
    particles_pet(&s_bits, x, y, z, ok, light_world_t(w, (int)floorf(x), (int)floorf(y), (int)floorf(z)));
}

void hand_hit_mark(const World *w, float x, float y, float z)
{
    int cx = (int)floorf(x), cy = (int)floorf(y), cz = (int)floorf(z);

    particles_burst(&s_bits, cx, cy, cz, BLOCK_WOOL_RED, light_world_t(w, cx, cy, cz));
}

void hand_dig(void)
{
    start();
    held_dig(&s_held);
}

bool hand_placed_after(World *w, int x, int y, int z)
{
    start();
    s_lit_age = HAND_LIGHT_REFRESH;
    return meshes_rebuild_cell(w, x, y, z); /* OPT-4 */
}

bool hand_place(World *w, const Camera *cam, const Player *player, int b, bool *placed, int at[3])
{
    RayHit hit;
    int x, y, z;

    start();
    held_swing(&s_held);
    *placed = false;
    if (!hand_looked_at(w, cam, &hit) || !place_hit(w, player, cam, &hit, b, &x, &y, &z))
        return true; /* row 5-09: a chest faces the player */
    *placed = true;
    at[0] = x;
    at[1] = y;
    at[2] = z;
    return hand_placed_after(w, x, y, z);
}

bool hand_door(World *w, const Player *player, int x, int y, int z)
{
    start();
    held_swing(&s_held);
    if (!door_toggle(w, player, x, y, z) && !shape_toggle(w, player, x, y, z) && /* shp-: a trapdoor, a gate */
        !circuit_use(w, x, y, z)) /* circ-: a lever, a button, a repeater */
        return true;
    if (world_get(w, x, y, z) == BLOCK_NOTE_BLOCK) /* BUILD-6: the note it is set to now */
        sound_play_rate(SFX_NOTE, 0.9f, note_rate(world_shape_state(w, x, y, z) & NOTE_PITCH));
    return meshes_rebuild_cell(w, x, y, z); /* OPT-4 */
}

bool hand_farm(const World *w, int x, int y, int z)
{
    start();
    held_swing(&s_held);
    return meshes_rebuild_cell(w, x, y, z); /* OPT-4 */
}

void hand_step(const World *w, float dt)
{
    start();
    held_step(&s_held, dt);
    particles_step(&s_bits, w, dt);
    s_lit_age += dt;
}

/* LIGHT-17: the eye's light for the specks, worked out every
 * HAND_LIGHT_REFRESH seconds or when the eye's cell changes. */
void hand_air(const World *w, bool underworld, float x, float y, float z, float dt)
{
    static float s_t, s_age = HAND_LIGHT_REFRESH;
    static int s_at[3];
    int c[3] = { (int)floorf(x), (int)floorf(y), (int)floorf(z) };

    start();
    s_age += dt;
    if (s_age >= HAND_LIGHT_REFRESH || c[0] != s_at[0] || c[1] != s_at[1] || c[2] != s_at[2]) {
        s_t = light_world_t(w, c[0], c[1], c[2]);
        s_at[0] = c[0];
        s_at[1] = c[1];
        s_at[2] = c[2];
        s_age = 0.0f;
    }
    specks_step(&s_specks, specks_here(underworld, light_t_sky(s_t)), underworld, x, y, z, s_t, dt);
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
    int i, n = 0;

    start();
    s_bit_verts = gpu_frame_mem(&s_bit_verts_mem, (PARTICLES_MAX + SPECKS_MAX) * MESH_QUAD_VERTS * sizeof *s_bit_verts);
    if (!s_bit_verts)
        return;
    for (i = 0; i < PACK_SPOTS; i++) {
        PackedVertex *v = s_bit_verts + n * MESH_QUAD_VERTS;
        PackSpot s;
        int f;

        pack_spot(&s, cam->x, cam->y, cam->z, i);
        f = particles_pack(&s_bits, cam, &s, v);
        f += particles_pack(&s_specks.ps, cam, &s, v + f * MESH_QUAD_VERTS); /* LIGHT-17 */
        gpu_draw_spot(v, f, &s, mvp);
        n += f;
    }
    if (n > 0) /* only the vertices written this frame */
        GSPGPU_FlushDataCache(s_bit_verts, n * MESH_QUAD_VERTS * sizeof *s_bit_verts);
}

void hand_draw_held(const World *w, const Camera *cam, const Mat4 *proj, int held)
{
    Mat4 place, m;
    int n;

    start();
    s_held_verts = gpu_frame_mem(&s_held_verts_mem, HELD_VERTS_MAX * sizeof *s_held_verts);
    if (s_held_verts) {
        held_want(&s_held, held);
        held = held_shown(&s_held); /* a slot change swaps it at the bottom */
        n = held_build(held, eye_light(w, cam), s_held_verts);
        if (n > 0) {
            GSPGPU_FlushDataCache(s_held_verts, n * sizeof *s_held_verts);
            heldpose_place(&place, heldpose_kind(held), &s_held); /* hold-: by the kind of thing */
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

void hand_bob(float phase, float amp)
{
    start();
    held_bob(&s_held, phase, amp);
}

float hand_swing(void)
{
    return held_dip(&s_held);
}

void hand_exit(void)
{
    gpu_frame_mem_free(&s_bit_verts_mem);
    gpu_frame_mem_free(&s_held_verts_mem);
    s_bit_verts = NULL;
    s_held_verts = NULL;
}
