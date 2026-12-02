#ifndef GPU_STATE_H
#define GPU_STATE_H

/* The register writes behind gpu.c, one function per part of the PICA200
 * pipeline. Each adds commands to libctru's current GPUCMD buffer.
 * 3DS only, except gpu_state_input.c and gpu_state_pack.c, which
 * tests/test_gpu_state.c runs on the PC (tests/gpu_fake.h). */

#include <3ds.h>

#include "mat4.h"

/* The top screen's buffer is stored turned a quarter turn: 240 wide,
 * 400 tall. */
#define GPU_TOP_W 240
#define GPU_TOP_H 400

/* Colour buffer (RGBA8) and depth buffer (24-bit depth, 8-bit stencil),
 * both GPU_TOP_W x GPU_TOP_H, in VRAM. */
void gpu_state_framebuffer(void *color, void *depth);

void gpu_state_viewport(void);

/* Back faces culled, depth test on (nearer wins), no blending. */
void gpu_state_fragment_ops(void);

/* Texture unit 0 reads `tex` (tiled RGBA8, w x h, in linear memory),
 * nearest texel, clamped at the edges. */
void gpu_state_texture(const void *tex, int w, int h);

/* Colour = texture colour times vertex colour, then fogged (row 3-04):
 * mixed towards the fog's colour as the vertex colour's alpha drops from 1
 * (none) to 0 (all fog). Alpha = the texture's (row 4-01). */
void gpu_state_texenv(void);

/* The fog's colour (row 3-04), 0xAABBGGRR as the combiner holds it. */
void gpu_state_fog_color(u32 abgr);

/* OPT-2 (12-02): the vertex format and the uniforms are sent only when
 * they change (gpu_state_input.c). What the GPU holds is remembered from
 * this frame's commands; gpu_state_forget() starts again, at each frame's
 * start, after shaderProgramUse(). */
#define GPU_STATE_INPUT_NONE 0u
#define GPU_STATE_INPUT_PACKED 0xFFFFFFFFu
void gpu_state_forget(void);

/* Is the vertex format `format` (a MeshVertex stride, or
 * GPU_STATE_INPUT_PACKED) the one last sent? If not, it is about to be:
 * remembered. */
bool gpu_state_input_same(u32 format);

/* Vertices come from `verts`: position (3 floats), texture coordinates
 * (2 floats), brightness (3 floats), torch light (1 float, row 3-03),
 * `stride` bytes apart (MeshVertex). */
void gpu_state_vertex_input(const void *verts, unsigned stride);

/* oom- (12-01): vertices come packed from `verts` (mesh_pack.h's
 * PackedVertex), their corner numbers from `indices` (16-bit); returns the
 * corner numbers' place for gpu_state_draw_elements(). Both in linear
 * memory (gpu_state_pack.c). */
u32 gpu_state_packed_input(const void *verts, const void *indices);

/* Draw count corner numbers as separate triangles, from index_offset
 * (gpu_state_packed_input()). */
void gpu_state_draw_elements(int count, u32 index_offset);

/* OPT-2: one packed chunk mesh (faces faces of PackedVertex at verts,
 * corner numbers quads: mesh_pack_indices() for MESH_PACK_DRAW_FACES) moved
 * by off (OPT-9: from the eye) through mvp: off into uniform off_reg, mvp
 * into mvp_reg, each only if changed, then MESH_PACK_DRAW_FACES at a time. */
void gpu_state_draw_packed(const void *verts, int faces, const void *quads, int off_reg, int mvp_reg,
                           const float off[4], const Mat4 *mvp);

/* Load a 4x4 matrix into the float uniform at register `reg` (OPT-2: if it
 * does not hold it already). */
void gpu_state_uniform(int reg, const Mat4 *m);

/* Load (x, y, z, w) into the float uniform at register `reg` (OPT-2: if
 * it does not hold it already). */
void gpu_state_uniform_vec4(int reg, float x, float y, float z, float w);

/* The depth test and depth writes on (the world: nearer wins), or both off
 * (the sky: drawn first, behind everything). */
void gpu_state_depth_write(bool on);

/* Blending by the new colour's alpha, the depth test on and depth writes
 * off (row 4-01: water, drawn after the solid world) and no faces culled
 * (overnight 11-30: water), or back to the plain copy, the depth test and
 * writes on and back faces culled (as gpu_state_fragment_ops()). */
void gpu_state_see_through(bool on);

/* Draw `count` vertices as separate triangles. */
void gpu_state_draw_triangles(int count);

/* Write the finished picture out of the GPU's caches. Last thing in a frame. */
void gpu_state_flush(void);

#endif
