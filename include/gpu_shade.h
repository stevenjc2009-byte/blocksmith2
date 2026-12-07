#ifndef GPU_SHADE_H
#define GPU_SHADE_H

/* OPT-9 (12-02): the numbers the vertex shader (vshader.v.pica) needs for a
 * draw, worked out once on the CPU instead of for every vertex. Pure C, so
 * tests/test_vshader.c can run the shader itself on the PC with them. */

#include <stdbool.h>

#include "mat4.h"

/* The light and the fog the draws are drawn with (gpu.h's gpu_set_light(),
 * gpu_set_fog()). */
typedef struct {
    float light[3];
    float eye[3]; /* where the fog is measured from, on steps the GPU's numbers hold (shade_fog()) */
    float start, slope;
    float axes[3]; /* 1 for the ways the fog counts */
    float dip;     /* LIGHT-2: how far the torch light has sunk this frame, 0 (steady) .. 0.1 */
    float deep;    /* LIGHT-7: 0 near the surface .. 1 deep down; the cave's floor light halves */
    float night;   /* PLAY-8: night sight, 0 (none) .. 1: the floor light raised to POTION_NIGHT_FLOOR */
    float held;    /* LIGHT-10: the light in the player's hand, 0 (none) .. 1 (shade_held()) */
    float held_at[3]; /* LIGHT-10: where that light is, in blocks */
} Shade;

/* How a mesh's numbers are scaled: whole numbers for a packed mesh
 * (mesh_pack.h), 1s for MeshVertex; and its place. */
typedef struct {
    float step;       /* a position's unit, in blocks */
    float uv, rgb, t; /* what the others are times to be themselves again */
    float at[3];      /* the mesh's corner, in blocks */
} ShadeMesh;

/* OPT-5 (12-02): a packed model made once, stood somewhere (an animal,
 * creature_model.h): its texture coordinates and brightness as any packed
 * mesh's, each t 1. Its x runs along (cs, sn) across the ground (the cosine
 * and sine of its yaw) and its z a quarter turn on. */
typedef struct {
    float step;    /* a position's unit, in blocks */
    float at[3];   /* where its origin is */
    float cs, sn;
    float t;       /* its torch light and sky's darkness (mesh.h's t) */
    float tint[3]; /* its colour: the brightness times this */
} ShadeTurned;

/* The shader's uniforms, in its order, each (x, y, z, w). */
typedef struct {
    Mat4 mvp;
    float posoff[4], packk[4], lightk[4], lightd[4], cavek[4], warmk[4], fogk[4];
    float heldoff[4], heldk[4]; /* LIGHT-10 */
} ShadeUni;

void shade_light(Shade *s, float r, float g, float b);

/* LIGHT-2: how far a torch's light sinks below steady at `seconds`: 0 to
 * SHADE_FLICKER_MAX, three slow sines of unrelated speeds, so it never
 * settles into a beat. */
#define SHADE_FLICKER_MAX 0.10f
float shade_flicker(float seconds);

/* LIGHT-7: how deep the eye is, 0 at height 32 or above to 1 at height 8
 * or below (world y; the sea and the hills are above 32). */
float shade_deep(float eye_y);

/* The torch dip and the depth for the draws after (both 0 is the old look). */
void shade_look(Shade *s, float dip, float deep);

/* PLAY-8: night sight for the draws after (potion.h's potion_night(); 0 is
 * the old look): every vertex at least lerp(the cave floor,
 * POTION_NIGHT_FLOOR, night) bright. The picture only: no light level a
 * monster or plant reads changes. */
void shade_night(Shade *s, float night);

/* LIGHT-10: a light-giving block held at (x, y, z) (the eye) for the draws
 * after: the torch light there SHADE_HELD_PEAK * glow, falling off with the
 * square of the distance to none at SHADE_HELD_REACH blocks; a placed
 * torch's brighter light still wins. glow 0 is the old look. */
#define SHADE_HELD_PEAK 0.8f
#define SHADE_HELD_REACH 8.0f
void shade_held(Shade *s, float glow, float x, float y, float z);

/* LIGHT-10: how much light `block` gives held: 1 for a torch, a lantern, a
 * jack o'lantern, a lit lamp or a glow crystal (block_emits_light()), 0 for
 * anything else (lava and a rift cannot be held). */
float shade_held_glow(int block);

/* Fog as gpu_set_fog_under()'s (all_ways) or gpu_set_fog()'s; end not past
 * start is none. The eye goes on the nearest 128th of a block (coarser past
 * 1024 blocks out: the GPU's numbers hold 17 bits), so a packed mesh's
 * positions from it are whole and chunks side by side meet exactly. */
void shade_fog(Shade *s, float ex, float ey, float ez, float start, float end, bool all_ways);

/* A mesh as MeshVertex holds it. */
void shade_mesh_plain(ShadeMesh *m);

/* A packed mesh (mesh_pack.h) whose corner is (x, y, z), its positions in
 * steps of `step` blocks (1 / MESH_PACK_POS for a chunk's). */
void shade_mesh_packed(ShadeMesh *m, float x, float y, float z, float step);

/* The uniforms for mesh m through mvp. */
void shade_uniforms(const Shade *s, const ShadeMesh *m, const Mat4 *mvp, ShadeUni *out);

/* The uniforms for a turned model through mvp. */
void shade_turned(const Shade *s, const ShadeTurned *m, const Mat4 *mvp, ShadeUni *out);

/* posoff alone: for the next mesh when only its corner is new. */
void shade_place(const Shade *s, const ShadeMesh *m, ShadeUni *out);

#endif
