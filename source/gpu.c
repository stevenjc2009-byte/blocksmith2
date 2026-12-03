#include <string.h>

#include <3ds.h>

#include "blocktex.h"
#include "gpu.h"
#include "gpu_shade.h"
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
/* OPT-9: the vertex shader's uniforms (gpu_shade.h) and their registers. */
enum { U_MVP, U_POSOFF, U_PACKK, U_LIGHTK, U_LIGHTD, U_CAVEK, U_WARMK, U_FOGK, U_COUNT };
static const char *const k_uniform[U_COUNT] = { "mvp",    "posoff", "packk", "lightk",
                                                "lightd", "cavek",  "warmk", "fogk" };
static s8 s_reg[U_COUNT];
static Shade s_shade; /* the draws' light and fog */
/* The last packed draw's, while the numbers the GPU holds are still its. */
static ShadeUni s_packed;
static Mat4 s_packed_mvp;
static bool s_packed_on;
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
    tex_swizzle(flat, s_tex, BLOCKTEX_SIZE, BLOCKTEX_HEIGHT);
    water_anim_reset(); /* overnight 11-30: water: picture 0 again */
    GSPGPU_FlushDataCache(s_tex, BLOCKTEX_TEXELS * sizeof *s_tex);
}

bool gpu_init(void)
{
    const size_t fb_bytes = GPU_TOP_W * GPU_TOP_H * 4;
    int k;

    s_color_buf = vramAllocAt(fb_bytes, VRAM_ALLOC_A);
    s_depth_buf = vramAllocAt(fb_bytes, VRAM_ALLOC_B);
    s_cmd_buf = linearAlloc(CMD_WORDS * 4);
    s_tex = linearAlloc(BLOCKTEX_TEXELS * 4);
    s_quads = linearAlloc(MESH_PACK_DRAW_FACES * MESH_QUAD_INDICES * sizeof *s_quads);
    if (!s_color_buf || !s_depth_buf || !s_cmd_buf || !s_tex || !s_quads)
        return false;
    mesh_pack_indices(s_quads, MESH_PACK_DRAW_FACES);
    GSPGPU_FlushDataCache(s_quads, MESH_PACK_DRAW_FACES * MESH_QUAD_INDICES * sizeof *s_quads);
    memset(s_tex, 0, BLOCKTEX_TEXELS * 4); /* until gpu_upload_atlas() */

    s_dvlb = DVLB_ParseFile((u32 *)vshader_shbin, vshader_shbin_size);
    if (!s_dvlb)
        return false;
    shaderProgramInit(&s_prog);
    s_prog_ready = true;
    shaderProgramSetVsh(&s_prog, &s_dvlb->DVLE[0]);
    for (k = 0; k < U_COUNT; k++) {
        s_reg[k] = shaderInstanceGetUniformLocation(s_prog.vertexShader, k_uniform[k]);
        if (s_reg[k] < 0)
            return false;
    }
    return true;
}

static void send_vec4(int u, const float v[4])
{
    gpu_state_uniform_vec4(s_reg[u], v[0], v[1], v[2], v[3]);
}

/* OPT-9: a draw's uniforms but mvp and posoff, sent (only if changed). */
static void send_shade(const ShadeUni *u)
{
    send_vec4(U_PACKK, u->packk);
    send_vec4(U_LIGHTK, u->lightk);
    send_vec4(U_LIGHTD, u->lightd);
    send_vec4(U_CAVEK, u->cavek);
    send_vec4(U_WARMK, u->warmk);
    send_vec4(U_FOGK, u->fogk);
}

void gpu_frame_begin(void)
{
    GPUCMD_SetBuffer(s_cmd_buf, CMD_WORDS, 0);
    gpu_state_framebuffer(s_color_buf, s_depth_buf);
    gpu_state_viewport();
    shaderProgramUse(&s_prog);
    gpu_state_forget(); /* OPT-2: a new command list: send all state again */
    gpu_state_fragment_ops();
    gpu_state_texture(s_tex, BLOCKTEX_SIZE, BLOCKTEX_HEIGHT);
    gpu_state_texenv();
    s_packed_on = false;
    gpu_set_light(1.0f);
    gpu_set_fog(0.0f, 0.0f, 0.0f, 0.0f);
}

void gpu_draw(const MeshVertex *verts, int count, const Mat4 *mvp)
{
    ShadeMesh m;
    ShadeUni u;

    if (count <= 0)
        return;
    s_packed_on = false;
    shade_mesh_plain(&m);
    shade_uniforms(&s_shade, &m, mvp, &u);
    send_shade(&u);
    gpu_state_vertex_input(verts, sizeof *verts);
    send_vec4(U_POSOFF, u.posoff);
    gpu_state_uniform(s_reg[U_MVP], &u.mvp);
    gpu_state_draw_triangles(count);
}

void gpu_draw_packed(const void *verts, int faces, float ox, float oz, const Mat4 *mvp)
{
    ShadeMesh m;

    if (faces <= 0 || !verts)
        return;
    shade_mesh_packed(&m, ox, 0.0f, oz, 1.0f / MESH_PACK_POS);
    if (s_packed_on && memcmp(mvp, &s_packed_mvp, sizeof *mvp) == 0) {
        shade_place(&s_shade, &m, &s_packed); /* the next chunk: only its corner is new */
    } else {
        shade_uniforms(&s_shade, &m, mvp, &s_packed);
        send_shade(&s_packed);
        s_packed_mvp = *mvp;
        s_packed_on = true;
    }
    gpu_state_draw_packed(verts, faces, s_quads, s_reg[U_POSOFF], s_reg[U_MVP], s_packed.posoff,
                          &s_packed.mvp);
}

void gpu_draw_turned(const void *verts, int faces, const ShadeTurned *at, const Mat4 *mvp)
{
    ShadeUni u;

    if (faces <= 0 || !verts)
        return;
    s_packed_on = false;
    shade_turned(&s_shade, at, mvp, &u);
    send_shade(&u);
    gpu_state_draw_packed(verts, faces, s_quads, s_reg[U_POSOFF], s_reg[U_MVP], u.posoff, &u.mvp);
}

void gpu_draw_spot(const PackedVertex *verts, int faces, const PackSpot *s, const Mat4 *mvp)
{
    ShadeMesh m;
    ShadeUni u;

    if (faces <= 0)
        return;
    s_packed_on = false;
    shade_mesh_packed(&m, s->at[0], s->at[1], s->at[2], 1.0f / s->per);
    shade_uniforms(&s_shade, &m, mvp, &u);
    send_shade(&u);
    gpu_state_draw_packed(verts, faces, s_quads, s_reg[U_POSOFF], s_reg[U_MVP], u.posoff, &u.mvp);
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
    s_packed_on = false;
    shade_light(&s_shade, light, light, light);
}

void gpu_set_light_rgb(float r, float g, float b)
{
    s_packed_on = false;
    shade_light(&s_shade, r, g, b);
}

void gpu_set_look(float dip, float deep)
{
    s_packed_on = false;
    shade_look(&s_shade, dip, deep);
}

void gpu_set_fog(float ex, float ez, float start, float end)
{
    s_packed_on = false;
    shade_fog(&s_shade, ex, 0.0f, ez, start, end, false);
}

void gpu_set_fog_under(float ex, float ey, float ez, float start, float end)
{
    s_packed_on = false;
    shade_fog(&s_shade, ex, ey, ez, start, end, true);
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
