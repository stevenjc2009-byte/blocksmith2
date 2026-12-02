#include <string.h>

#include "gpu_state.h"

/* OPT-2 (12-02): the vertex input, the shader's uniforms and array draws
 * (gpu_state.h), moved out of gpu_state.c, now sent only when they change:
 * a chunk drawn with the format and mvp the last one left sends its
 * corner, its buffer's place and the draw, not 52 words of format and 20
 * of matrix again. What the GPU holds is remembered from the commands this
 * frame has sent; gpu_state_forget() starts again (each frame). */

#define UNIFORM_REGS 96 /* the vertex shader's float uniforms */

static u32 s_input; /* the vertex format sent: GPU_STATE_INPUT_* or a stride */
static u32 s_uni[UNIFORM_REGS][4];
static bool s_uni_ok[UNIFORM_REGS];

void gpu_state_forget(void)
{
    s_input = GPU_STATE_INPUT_NONE;
    memset(s_uni_ok, 0, sizeof s_uni_ok);
}

bool gpu_state_input_same(u32 format)
{
    if (s_input == format)
        return true;
    s_input = format;
    return false;
}

void gpu_state_vertex_input(const void *verts, unsigned stride)
{
    u32 fmt[2], perm[2], bufs[12 * 3];

    GPUCMD_AddWrite(GPUREG_ATTRIBBUFFERS_LOC, osConvertVirtToPhys(verts) >> 3);
    if (gpu_state_input_same(stride)) /* the rest is as the last draw left it */
        return;
    fmt[0] = GPU_ATTRIBFMT(0, 3, GPU_FLOAT) | GPU_ATTRIBFMT(1, 2, GPU_FLOAT) |
             GPU_ATTRIBFMT(2, 3, GPU_FLOAT) | GPU_ATTRIBFMT(3, 1, GPU_FLOAT);
    fmt[1] = (4 - 1) << 28; /* four attributes (row 3-03 added torch light), none fixed */
    GPUCMD_AddIncrementalWrites(GPUREG_ATTRIBBUFFERS_FORMAT_LOW, fmt, 2);
    GPUCMD_AddMaskedWrite(GPUREG_VSH_INPUTBUFFER_CONFIG, 0xB, 0xA0000000 | (4 - 1));
    GPUCMD_AddWrite(GPUREG_VSH_NUM_ATTR, 4 - 1);
    perm[0] = 0x3210; /* attribute n -> shader input vn */
    perm[1] = 0;
    GPUCMD_AddIncrementalWrites(GPUREG_VSH_ATTRIBUTES_PERMUTATION_LOW, perm, 2);

    /* Buffer 0 holds all four attributes; the other eleven are off. */
    memset(bufs, 0, sizeof bufs);
    bufs[0] = 0;      /* offset from ATTRIBBUFFERS_LOC */
    bufs[1] = 0x3210; /* attributes 0, 1, 2, 3 in that order */
    bufs[2] = (stride << 16) | (4u << 28);
    GPUCMD_AddIncrementalWrites(GPUREG_ATTRIBBUFFER0_OFFSET, bufs, 12 * 3);
}

/* Do registers reg .. reg + n - 1 already hold words (4 each)? If not,
 * they are about to: remembered. */
static bool uniform_same(int reg, const u32 *words, int n)
{
    bool same = true;
    int k;

    if (reg < 0 || reg + n > UNIFORM_REGS)
        return false;
    for (k = 0; k < n && same; k++)
        same = s_uni_ok[reg + k] && memcmp(s_uni[reg + k], words + 4 * k, sizeof s_uni[0]) == 0;
    if (same)
        return true;
    for (k = 0; k < n; k++) {
        memcpy(s_uni[reg + k], words + 4 * k, sizeof s_uni[0]);
        s_uni_ok[reg + k] = true;
    }
    return false;
}

void gpu_state_uniform(int reg, const Mat4 *m)
{
    u32 words[16];

    mat4_uniform_words(m, words);
    if (uniform_same(reg, words, 4))
        return;
    GPUCMD_AddWrite(GPUREG_VSH_FLOATUNIFORM_CONFIG, 0x80000000 | (u32)reg);
    GPUCMD_AddWrites(GPUREG_VSH_FLOATUNIFORM_DATA, words, 16);
}

void gpu_state_uniform_vec4(int reg, float x, float y, float z, float w)
{
    const float v[4] = { w, z, y, x }; /* stored last to first, as mat4_uniform_words() */
    u32 words[4];

    memcpy(words, v, sizeof words);
    if (uniform_same(reg, words, 1))
        return;
    GPUCMD_AddWrite(GPUREG_VSH_FLOATUNIFORM_CONFIG, 0x80000000 | (u32)reg);
    GPUCMD_AddWrites(GPUREG_VSH_FLOATUNIFORM_DATA, words, 4);
}

void gpu_state_draw_triangles(int count)
{
    GPUCMD_AddMaskedWrite(GPUREG_PRIMITIVE_CONFIG, 0x2, GPU_TRIANGLES);
    GPUCMD_AddWrite(GPUREG_RESTART_PRIMITIVE, 1);
    GPUCMD_AddWrite(GPUREG_INDEXBUFFER_CONFIG, 0x80000000);
    GPUCMD_AddWrite(GPUREG_NUMVERTICES, (u32)count);
    GPUCMD_AddWrite(GPUREG_VERTEX_OFFSET, 0);
    GPUCMD_AddMaskedWrite(GPUREG_GEOSTAGE_CONFIG2, 0x1, 1);  /* array drawing on */
    GPUCMD_AddMaskedWrite(GPUREG_START_DRAW_FUNC0, 0x1, 0);  /* drawing mode */
    GPUCMD_AddWrite(GPUREG_DRAWARRAYS, 1);
    GPUCMD_AddMaskedWrite(GPUREG_START_DRAW_FUNC0, 0x1, 1);  /* back to setup mode */
    GPUCMD_AddMaskedWrite(GPUREG_GEOSTAGE_CONFIG2, 0x1, 0);  /* array drawing off */
    GPUCMD_AddWrite(GPUREG_VTX_FUNC, 1);                     /* clear post-vertex cache */
}
