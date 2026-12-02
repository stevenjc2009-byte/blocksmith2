#define GPU_FAKE /* tests/3ds.h: the GPU parts (gpu_fake.h) */

#include <string.h>

#include "../source/gpu_state_input.c"
#include "../source/gpu_state_pack.c"

#include "test.h"

/* OPT-2 (12-02): the game's own vertex-input, uniform and draw commands
 * (gpu_state_input.c, gpu_state_pack.c) run on the PC into a model of the
 * GPU's registers. A frame of draws sent with the state remembered must
 * leave the GPU exactly as when every draw sends all of it (the old way:
 * gpu_state_forget() before each), at every draw; and a draw whose state
 * is already there must take fewer command words. */

#define MODEL_REGS 0x400
#define MODEL_UNIS 96
#define MAX_SNAPS 16

static u32 s_reg[MODEL_REGS];
static u32 s_uni_model[MODEL_UNIS][4];
static int s_uni_at, s_uni_word;
static long s_cmd_words;
static int s_snaps;
static u32 s_snap_reg[MAX_SNAPS][MODEL_REGS];
static u32 s_snap_uni[MAX_SNAPS][MODEL_UNIS][4];

/* The linear memory the draws read from: physical address 0x20000000 on. */
static _Alignas(16) unsigned char s_arena[3u << 19];

u32 osConvertVirtToPhys(const void *addr)
{
    const unsigned char *p = addr;

    if (p < s_arena || p >= s_arena + sizeof s_arena)
        return 0x30000000u;
    return 0x20000000u + (u32)(p - s_arena);
}

static void model_write(u32 reg, u32 mask, u32 val)
{
    u32 keep = 0;
    int b;

    if (reg == GPUREG_VSH_FLOATUNIFORM_DATA) {
        if (s_uni_at < MODEL_UNIS)
            s_uni_model[s_uni_at][s_uni_word] = val;
        if (++s_uni_word == 4) {
            s_uni_word = 0;
            s_uni_at++;
        }
        return;
    }
    for (b = 0; b < 4; b++)
        if (!(mask & (1u << b)))
            keep |= 0xFFu << (8 * b);
    s_reg[reg] = (s_reg[reg] & keep) | (val & ~keep);
    if (reg == GPUREG_VSH_FLOATUNIFORM_CONFIG) {
        s_uni_at = (int)(val & 0x7F);
        s_uni_word = 0;
    }
    if ((reg == GPUREG_DRAWELEMENTS || reg == GPUREG_DRAWARRAYS) && s_snaps < MAX_SNAPS) {
        memcpy(s_snap_reg[s_snaps], s_reg, sizeof s_reg);
        /* Not draw state: where the next uniform write goes (the uniforms
         * themselves are in s_uni_model). */
        s_snap_reg[s_snaps][GPUREG_VSH_FLOATUNIFORM_CONFIG] = 0;
        memcpy(s_snap_uni[s_snaps], s_uni_model, sizeof s_uni_model);
        s_snaps++;
    }
}

/* libctru's: one command, its words padded to an even count. */
void GPUCMD_Add(u32 header, const u32 *param, u32 paramlength)
{
    u32 reg = header & 0x3FF, mask = (header >> 16) & 0xF, k;

    for (k = 0; k < paramlength; k++)
        model_write((header >> 31) ? reg + k : reg, mask, param[k]);
    s_cmd_words += (long)((1 + paramlength + 1) & ~1u);
}

#define REG_MVP 0
#define REG_PACKK 5
#define REG_PACKOFF 6
#define FACES_A 100
#define FACES_B 120
#define FACES_BIG (MESH_PACK_DRAW_FACES + 10)

static uint16_t *s_quads;
static PackedVertex *s_a, *s_b, *s_big;
static MeshVertex *s_float;

static void arena_setup(void)
{
    unsigned char *p = s_arena;

    s_quads = (uint16_t *)p;
    p += MESH_PACK_DRAW_FACES * MESH_QUAD_INDICES * sizeof *s_quads;
    s_a = (PackedVertex *)p;
    p += FACES_A * MESH_QUAD_VERTS * sizeof *s_a;
    s_b = (PackedVertex *)p;
    p += FACES_B * MESH_QUAD_VERTS * sizeof *s_b;
    s_float = (MeshVertex *)p;
    p += 36 * sizeof *s_float;
    s_big = (PackedVertex *)p;
    p += FACES_BIG * MESH_QUAD_VERTS * sizeof *s_big;
    CHECK_EQ_INT(p <= s_arena + sizeof s_arena, 1);
}

static void model_reset(void)
{
    memset(s_reg, 0, sizeof s_reg);
    memset(s_uni_model, 0, sizeof s_uni_model);
    s_uni_at = s_uni_word = 0;
    s_snaps = 0;
    gpu_state_forget();
}

/* One packed chunk as gpu.c's gpu_draw_packed() sends it; its words. */
static long packed(const PackedVertex *v, int faces, float ox, float oz, const Mat4 *mvp, bool old)
{
    long before = s_cmd_words;
    float off[4] = { ox, 0.0f, oz, 0.0f };

    if (old)
        gpu_state_forget();
    gpu_state_draw_packed(v, faces, s_quads, REG_PACKOFF, REG_MVP, off, mvp);
    return s_cmd_words - before;
}

/* A frame: chunks, a MeshVertex draw between (another format and mvp),
 * chunks again. w[k]: each draw's words. old: everything sent each draw. */
static void frame(bool old, long w[7])
{
    Mat4 m1, m2;

    mat4_persp_tilt(&m1, 1.0f, 1.6f, 0.1f, 160.0f);
    mat4_identity(&m2);
    model_reset();
    gpu_state_uniform_vec4(REG_PACKK, 1.0f / MESH_PACK_POS, 1.0f / MESH_PACK_UV, 1.0f / MESH_PACK_RGB,
                           1.0f / MESH_PACK_T);
    w[0] = packed(s_a, FACES_A, 0.0f, 0.0f, &m1, old);
    w[1] = packed(s_b, FACES_B, 16.0f, 0.0f, &m1, old);
    w[2] = packed(s_big, FACES_BIG, 32.0f, -16.0f, &m1, old);
    w[3] = s_cmd_words;
    if (old)
        gpu_state_forget();
    gpu_state_vertex_input(s_float, sizeof *s_float);
    gpu_state_uniform(REG_MVP, &m2);
    gpu_state_draw_triangles(36);
    w[3] = s_cmd_words - w[3];
    w[4] = packed(s_a, FACES_A, 0.0f, 0.0f, &m2, old);
    w[5] = packed(s_a, FACES_A, 0.0f, 0.0f, &m2, old);
    w[6] = packed(s_b, FACES_B, 16.0f, 0.0f, &m1, old);
}

void test_gpu_state(void)
{
    static u32 old_reg[MAX_SNAPS][MODEL_REGS], old_uni[MAX_SNAPS][MODEL_UNIS][4];
    long wo[7], wn[7];
    int old_snaps, k;

    arena_setup();
    frame(true, wo);
    old_snaps = s_snaps;
    memcpy(old_reg, s_snap_reg, sizeof old_reg);
    memcpy(old_uni, s_snap_uni, sizeof old_uni);
    frame(false, wn);

    /* The same draws, with the GPU in the same state at each. */
    CHECK_EQ_INT(old_snaps, 8); /* 1 + 1 + 2 (two batches) + 1 + 1 + 1 + 1 */
    CHECK_EQ_INT(s_snaps, old_snaps);
    for (k = 0; k < old_snaps && k < s_snaps; k++) {
        CHECK_EQ_INT(memcmp(s_snap_reg[k], old_reg[k], sizeof old_reg[k]), 0);
        CHECK_EQ_INT(memcmp(s_snap_uni[k], old_uni[k], sizeof old_uni[k]), 0);
    }
    /* The model sees the mvp: at draw 5 (k 4) it is m2, at draw 1 not. */
    CHECK_EQ_INT(memcmp(s_snap_uni[0], s_snap_uni[4], sizeof s_snap_uni[0]) != 0, 1);

    /* The first draw sends it all, as before. */
    CHECK_EQ_INT(wn[0], wo[0]);
    CHECK_EQ_INT(wo[0], 110);
    /* A second chunk, same format and mvp, another corner: fewer words
     * (the corner, the buffer's place, the draw). */
    CHECK_EQ_INT(wo[1], 110);
    CHECK_EQ_INT(wn[1], 42);
    CHECK_EQ_INT(wn[2] < wo[2], 1);
    /* Between: another format and mvp, sent (as many words as before). */
    CHECK_EQ_INT(wn[3], wo[3]);
    /* Back to packed, another corner, the mvp the float draw left: the
     * format and the corner sent again, not the mvp. */
    CHECK_EQ_INT(wo[4], 110);
    CHECK_EQ_INT(wn[4], 110 - 20);
    /* The very same draw again: no state at all, the buffer's place and
     * the draw only. */
    CHECK_EQ_INT(wn[5], 34);
    /* The mvp changed back: sent (20 words), not the format. */
    CHECK_EQ_INT(wn[6], 42 + 20);

    /* A new frame forgets: the first draw sends it all again. */
    gpu_state_forget();
    {
        Mat4 m;

        mat4_identity(&m);
        CHECK_EQ_INT(packed(s_a, FACES_A, 0.0f, 0.0f, &m, false), 110);
    }
}
