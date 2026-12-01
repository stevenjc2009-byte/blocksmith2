#include <string.h>

#include <3ds.h>

#include "blocktex.h"
#include "gpu.h"
#include "gpu_state.h"
#include "mesh_pack.h"
#include "texswizzle.h"
#include "vshader_shbin.h"
#include "water_anim.h"

/* 128 KB command buffer: a draw takes 94 words, and at view 5 (row 4-01)
 * 121 chunks can each have a mesh and a water mesh, 23 000 words with the
 * sky and the hand; libctru drops what does not fit. */
#define CMD_WORDS 0x8000

/* The clear colour until gpu_set_clear(), 0xRRGGBBAA: the same sky blue as
 * row 1-01. */
#define CLEAR_RGBA 0x6EAAF0FF
/* Depth clear: 0 is as far away as the depth buffer goes. */
#define CLEAR_DEPTH 0

static DVLB_s *s_dvlb;
static shaderProgram_s s_prog;
static bool s_prog_ready;
static s8 s_mvp_reg;
static s8 s_light_reg;
static s8 s_eye_reg; /* row 3-04: the fog's eye and its start and slope */
static s8 s_fog_reg;
static s8 s_axes_reg; /* overnight 11-30: water: which ways the fog counts */
static s8 s_packk_reg; /* oom- (12-01): packed meshes' scales and corner */
static s8 s_packoff_reg;
static bool s_packed_on; /* packk and packoff set for packed meshes */
static u16 *s_quads; /* linear memory: mesh_pack_indices() for the most a draw takes */
static u32 s_clear = CLEAR_RGBA; /* gpu_set_clear() */
static u32 *s_color_buf; /* VRAM bank A, RGBA8, GPU_TOP_W x GPU_TOP_H */
static u32 *s_depth_buf; /* VRAM bank B, depth 24 + stencil 8 */
static u32 *s_cmd_buf;   /* linear memory */
static u32 *s_tex;       /* linear memory, tiled RGBA8 block textures */

void gpu_upload_atlas(const uint32_t *flat)
{
    if (!s_tex)
        return;
    tex_swizzle(flat, s_tex, BLOCKTEX_SIZE, BLOCKTEX_SIZE);
    water_anim_reset(); /* overnight 11-30: water: picture 0 again */
    GSPGPU_FlushDataCache(s_tex, BLOCKTEX_SIZE * BLOCKTEX_SIZE * sizeof *s_tex);
}

bool gpu_init(void)
{
    const size_t fb_bytes = GPU_TOP_W * GPU_TOP_H * 4;

    s_color_buf = vramAllocAt(fb_bytes, VRAM_ALLOC_A);
    s_depth_buf = vramAllocAt(fb_bytes, VRAM_ALLOC_B);
    s_cmd_buf = linearAlloc(CMD_WORDS * 4);
    s_tex = linearAlloc(BLOCKTEX_SIZE * BLOCKTEX_SIZE * 4);
    s_quads = linearAlloc(MESH_PACK_DRAW_FACES * MESH_QUAD_INDICES * sizeof *s_quads);
    if (!s_color_buf || !s_depth_buf || !s_cmd_buf || !s_tex || !s_quads)
        return false;
    mesh_pack_indices(s_quads, MESH_PACK_DRAW_FACES);
    GSPGPU_FlushDataCache(s_quads, MESH_PACK_DRAW_FACES * MESH_QUAD_INDICES * sizeof *s_quads);
    memset(s_tex, 0, BLOCKTEX_SIZE * BLOCKTEX_SIZE * 4); /* until gpu_upload_atlas() */

    s_dvlb = DVLB_ParseFile((u32 *)vshader_shbin, vshader_shbin_size);
    if (!s_dvlb)
        return false;
    shaderProgramInit(&s_prog);
    s_prog_ready = true;
    shaderProgramSetVsh(&s_prog, &s_dvlb->DVLE[0]);
    s_mvp_reg = shaderInstanceGetUniformLocation(s_prog.vertexShader, "mvp");
    s_light_reg = shaderInstanceGetUniformLocation(s_prog.vertexShader, "light");
    s_eye_reg = shaderInstanceGetUniformLocation(s_prog.vertexShader, "eye");
    s_fog_reg = shaderInstanceGetUniformLocation(s_prog.vertexShader, "fog");
    s_axes_reg = shaderInstanceGetUniformLocation(s_prog.vertexShader, "fogaxes");
    s_packk_reg = shaderInstanceGetUniformLocation(s_prog.vertexShader, "packk");
    s_packoff_reg = shaderInstanceGetUniformLocation(s_prog.vertexShader, "packoff");
    return s_mvp_reg >= 0 && s_light_reg >= 0 && s_eye_reg >= 0 && s_fog_reg >= 0 &&
           s_axes_reg >= 0 && s_packk_reg >= 0 && s_packoff_reg >= 0;
}

/* oom-: the shader's scales for packed meshes (mesh_pack.h), or 1s and no
 * corner for MeshVertex. */
static void packed_scales(bool on)
{
    if (on == s_packed_on)
        return;
    s_packed_on = on;
    if (on) {
        gpu_state_uniform_vec4(s_packk_reg, 1.0f / MESH_PACK_POS, 1.0f / MESH_PACK_UV,
                               1.0f / MESH_PACK_RGB, 1.0f / MESH_PACK_T);
    } else {
        gpu_state_uniform_vec4(s_packk_reg, 1.0f, 1.0f, 1.0f, 1.0f);
        gpu_state_uniform_vec4(s_packoff_reg, 0.0f, 0.0f, 0.0f, 0.0f);
    }
}

void gpu_frame_begin(void)
{
    GPUCMD_SetBuffer(s_cmd_buf, CMD_WORDS, 0);
    gpu_state_framebuffer(s_color_buf, s_depth_buf);
    gpu_state_viewport();
    shaderProgramUse(&s_prog);
    gpu_state_fragment_ops();
    gpu_state_texture(s_tex, BLOCKTEX_SIZE, BLOCKTEX_SIZE);
    gpu_state_texenv();
    gpu_set_light(1.0f);
    gpu_set_fog(0.0f, 0.0f, 0.0f, 0.0f);
    s_packed_on = true;
    packed_scales(false);
}

void gpu_draw(const MeshVertex *verts, int count, const Mat4 *mvp)
{
    if (count <= 0)
        return;
    packed_scales(false);
    gpu_state_vertex_input(verts, sizeof *verts);
    gpu_state_uniform(s_mvp_reg, mvp);
    gpu_state_draw_triangles(count);
}

void gpu_draw_packed(const void *verts, int faces, float ox, float oz, const Mat4 *mvp)
{
    const PackedVertex *v = verts;
    int k, n;

    if (faces <= 0 || !v)
        return;
    packed_scales(true);
    gpu_state_uniform_vec4(s_packoff_reg, ox, 0.0f, oz, 0.0f);
    gpu_state_uniform(s_mvp_reg, mvp);
    for (k = 0; k < faces; k += n) {
        n = faces - k < MESH_PACK_DRAW_FACES ? faces - k : MESH_PACK_DRAW_FACES;
        gpu_state_draw_elements(n * MESH_QUAD_INDICES,
                                gpu_state_packed_input(v + k * MESH_QUAD_VERTS, s_quads));
    }
}

void gpu_draw_sky(const MeshVertex *verts, int count, const Mat4 *mvp)
{
    gpu_state_depth_write(false);
    gpu_draw(verts, count, mvp);
    gpu_state_depth_write(true);
}

void gpu_draw_front(const MeshVertex *verts, int count, const Mat4 *mvp)
{
    gpu_draw_sky(verts, count, mvp); /* the same state: no depth test or write */
}

void gpu_see_through(bool on)
{
    gpu_state_see_through(on);
}

void gpu_set_clear(uint32_t rgba)
{
    s_clear = rgba;
}

void gpu_set_light(float light)
{
    gpu_state_uniform_vec4(s_light_reg, light, light, light, 1.0f);
}

void gpu_set_light_rgb(float r, float g, float b)
{
    gpu_state_uniform_vec4(s_light_reg, r, g, b, 1.0f);
}

/* The fog's eye, start and slope, and which ways count (up and down too,
 * or across the ground only). */
static void set_fog(float ex, float ey, float ez, float start, float end, bool all_ways)
{
    float slope = end > start ? 1.0f / (end - start) : 0.0f;

    gpu_state_uniform_vec4(s_eye_reg, ex, ey, ez, 0.0f);
    gpu_state_uniform_vec4(s_fog_reg, start, slope, 0.0f, 0.0f);
    gpu_state_uniform_vec4(s_axes_reg, 1.0f, all_ways ? 1.0f : 0.0f, 1.0f, 0.0f);
}

void gpu_set_fog(float ex, float ez, float start, float end)
{
    set_fog(ex, 0.0f, ez, start, end, false);
}

void gpu_set_fog_under(float ex, float ey, float ez, float start, float end)
{
    set_fog(ex, ey, ez, start, end, true);
}

void gpu_water_animate(uint64_t ms)
{
    int wrote, k, half;

    if (!s_tex)
        return;
    wrote = water_anim_update(s_tex, ms);
    /* Only the runs written go out of the CPU's cache; the frame's
     * gpu_state_texture() clears the GPU's texture cache. */
    for (k = 0; k < 3; k++) /* fxi-: lava too */
        if (wrote & (1 << k))
            for (half = 0; half < 2; half++)
                GSPGPU_FlushDataCache(s_tex + water_anim_half_at(k == 2 ? TILE_LAVA : k ? TILE_WATER_FLOW : TILE_WATER, half),
                                      WATER_ANIM_HALF * sizeof *s_tex);
}

void gpu_set_fog_color(uint32_t rgba)
{
    u32 r = (rgba >> 24) & 0xFF, g = (rgba >> 16) & 0xFF, b = (rgba >> 8) & 0xFF;

    gpu_state_fog_color(0xFF000000u | (b << 16) | (g << 8) | r);
}

void gpu_frame_end(void)
{
    u32 *fb = (u32 *)gfxGetFramebuffer(GFX_TOP, GFX_LEFT, NULL, NULL);
    u32 *list;
    u32 words;

    gpu_state_flush();
    GPUCMD_Split(&list, &words);

    /* Clear colour, then depth: one fill at a time on the first filler.
     * Filling both at once and waiting on PSC1 hung in Azahar (row 1-03). */
    GX_MemoryFill(s_color_buf, s_clear, s_color_buf + GPU_TOP_W * GPU_TOP_H,
                  GX_FILL_TRIGGER | GX_FILL_32BIT_DEPTH, NULL, 0, NULL, 0);
    gspWaitForPSC0();
    GX_MemoryFill(s_depth_buf, CLEAR_DEPTH, s_depth_buf + GPU_TOP_W * GPU_TOP_H,
                  GX_FILL_TRIGGER | GX_FILL_32BIT_DEPTH, NULL, 0, NULL, 0);
    gspWaitForPSC0();

    GX_ProcessCommandList(list, words * 4, GX_CMDLIST_FLUSH);
    gspWaitForP3D();

    GX_DisplayTransfer(s_color_buf, GX_BUFFER_DIM(GPU_TOP_W, GPU_TOP_H),
                       fb, GX_BUFFER_DIM(GPU_TOP_W, GPU_TOP_H),
                       GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8) |
                       GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGB8));
    gspWaitForPPF();
}

void gpu_exit(void)
{
    if (s_prog_ready)
        shaderProgramFree(&s_prog);
    if (s_dvlb)
        DVLB_Free(s_dvlb);
    if (s_tex)
        linearFree(s_tex);
    if (s_quads)
        linearFree(s_quads);
    s_quads = NULL;
    if (s_cmd_buf)
        linearFree(s_cmd_buf);
    if (s_depth_buf)
        vramFree(s_depth_buf);
    if (s_color_buf)
        vramFree(s_color_buf);
    s_prog_ready = false;
    s_dvlb = NULL;
    s_tex = s_cmd_buf = s_depth_buf = s_color_buf = NULL;
}
