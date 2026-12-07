#ifndef GPU_H
#define GPU_H

#include <stdbool.h>
#include <stdint.h>

#include "gpu_shade.h"
#include "mat4.h"
#include "mesh.h"
#include "mesh_pack.h"

/* Our own PICA200 code for the top screen: register writes through
 * libctru's GPUCMD calls and a picasso shader, no citro3d (kickoff T-5).
 * Draws textured, depth-tested triangles from the block texture picture
 * (blocktex.h).
 *
 * Each frame: gpu_frame_begin(), any number of gpu_draw(), gpu_frame_end(). */

/* Call after gfxInitDefault(). Returns false if memory or the shader
 * could not be set up; call gpu_exit() either way. The block texture is
 * blank until gpu_upload_atlas(). */
bool gpu_init(void);

/* Row 7-12: the block picture (blocktex.h's layout, BLOCKTEX_SIZE square,
 * 0xRRGGBBAA, row by row from the top) to the GPU, in place of the last
 * (texpack_glue.h). Only between frames; it waits for the GPU's draw of
 * any frame in flight first (OPT-3, gpu_sync()). */
void gpu_upload_atlas(const uint32_t *flat);

/* Start a new frame's command list. */
void gpu_frame_begin(void);

/* Add `count` vertices (whole triangles) to the frame, placed by `mvp`.
 * `verts` must be in linear memory (linearAlloc) with the data cache
 * flushed, and must stay put until gpu_frame_end() returns. */
void gpu_draw(const MeshVertex *verts, int count, const Mat4 *mvp);

/* oom- (12-01): like gpu_draw(), for a packed chunk mesh (mesh_pack.h):
 * faces faces (MESH_QUAD_VERTS vertices each) of the chunk whose corner is
 * (ox, oz), drawn through the shared corner numbers. */
void gpu_draw_packed(const void *verts, int faces, float ox, float oz, const Mat4 *mvp);

/* OPT-12: and for one packed at spot s. */
void gpu_draw_spot(const PackedVertex *verts, int faces, const PackSpot *s, const Mat4 *mvp);

/* OPT-5 (12-02): the same for a packed model stood where at says, lit and
 * tinted by it (gpu_shade.h). */
void gpu_draw_turned(const void *verts, int faces, const ShadeTurned *at, const Mat4 *mvp);

/* Like gpu_draw(), but behind everything: no depth test and no depth
 * written, so whatever is drawn after it covers it. */
void gpu_draw_sky(const MeshVertex *verts, int count, const Mat4 *mvp);

/* Like gpu_draw(), but in front of everything drawn before it: no depth
 * test and no depth written (the held block, row 3-05; its faces never
 * cover each other, as it is a box and back faces are culled). */
void gpu_draw_front(const MeshVertex *verts, int count, const Mat4 *mvp);

/* See-through drawing (row 4-01: water) for the draws after it, on or off.
 * On: each pixel is mixed over what is there by its texture's alpha
 * (BLOCKTEX_WATER_ALPHA for water), depth tested but no depth written, so
 * what is behind still shows and is never hidden, and (overnight 11-30:
 * water) both sides of each face drawn, so the surface shows from under
 * it too. Off: solid drawing again, back faces culled. Leave it off at the
 * end of a frame. */
void gpu_see_through(bool on);

/* The colour gpu_frame_end() clears to, 0xRRGGBBAA: sky blue until it is
 * changed (the start screens), the sky's colour of the moment in the game
 * (skydraw.h). */
void gpu_set_clear(uint32_t rgba);

/* The light the draws after it are lit by: 1 full, less darker (day and
 * night, row 3-02). gpu_frame_begin() sets it back to 1. */
void gpu_set_light(float light);

/* The same, a light of its own colour per channel, each part 0 to 1
 * (overnight 11-30: water: blue-green under water; lighting: the moon's
 * light is a cool blue-silver, sky.h's SkyLook light_rgb). */
void gpu_set_light_rgb(float r, float g, float b);

/* LIGHT-2, LIGHT-7: the torch light's dip this frame (gpu_shade.h's
 * shade_flicker(), 0 steady) and the depth (shade_deep(), 0 near the
 * surface, 1 deep: the cave's floor light halves). Stay until set again. */
void gpu_set_look(float dip, float deep);

/* PLAY-8: night sight (gpu_shade.h's shade_night()), 0 none. Stays until set again. */
void gpu_set_night(float night);

/* LIGHT-10: the light a held block gives (gpu_shade.h's shade_held_glow(),
 * 0 none) at the eye (x, y, z), for the draws after it.
 * gpu_frame_begin() sets it back to none. */
void gpu_set_held(float glow, float x, float y, float z);

/* Fog for the draws after it (row 3-04): none out to `start` blocks from
 * the eye at (ex, ez) across the ground (height not counted), all the fog's
 * colour from `end` on, an even mix between. `end` not past `start` is no
 * fog; gpu_frame_begin() turns it off. */
void gpu_set_fog(float ex, float ez, float start, float end);

/* The same, but measured from the eye at (ex, ey, ez) every way, up and
 * down too (overnight 11-30: water: the fog under water). gpu_set_fog()
 * goes back to across the ground. */
void gpu_set_fog_under(float ex, float ey, float ez, float start, float end);

/* Overnight 11-30: water. Bring the moving water tiles (water_anim.h) up to
 * the pictures for `ms` milliseconds into the game, in the texture the
 * frame draws with: between gpu_frame_begin() and gpu_frame_end() (the GPU
 * reads it at gpu_frame_end(), after the last frame's draws are done; with
 * OVERLAP, OPT-3, at gpu_present(), so it is written there). */
void gpu_water_animate(uint64_t ms);

/* The fog's colour, 0xRRGGBBAA (the alpha is not used): the sky's colour of
 * the moment (skydraw.h). */
void gpu_set_fog_color(uint32_t rgba);

/* Clear to the colour from gpu_set_clear(), run the frame's commands and
 * copy the picture into the top screen's current framebuffer. Call before
 * gfxSwapBuffers(). With OVERLAP on (OPT-3, gpu_pipe.h) the list is kept
 * for gpu_present() instead. */
void gpu_frame_end(void);

void gpu_exit(void);

#endif
