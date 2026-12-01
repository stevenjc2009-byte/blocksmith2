#include <string.h>

#include "gpu_state.h"
#include "mesh_pack.h"

/* oom- (12-01): packed chunk meshes (gpu_state.h, mesh_pack.h). */

u32 gpu_state_packed_input(const void *verts, const void *indices)
{
    u32 vpa = osConvertVirtToPhys(verts), ipa = osConvertVirtToPhys(indices);
    u32 base = (vpa < ipa ? vpa : ipa) & ~7u;
    u32 fmt[2], perm[2], bufs[12 * 3];

    GPUCMD_AddWrite(GPUREG_ATTRIBBUFFERS_LOC, base >> 3);
    fmt[0] = GPU_ATTRIBFMT(0, 3, GPU_SHORT) | GPU_ATTRIBFMT(1, 2, GPU_SHORT) |
             GPU_ATTRIBFMT(2, 4, GPU_UNSIGNED_BYTE) | GPU_ATTRIBFMT(3, 1, GPU_SHORT);
    fmt[1] = (4 - 1) << 28; /* four attributes, none fixed */
    GPUCMD_AddIncrementalWrites(GPUREG_ATTRIBBUFFERS_FORMAT_LOW, fmt, 2);
    GPUCMD_AddMaskedWrite(GPUREG_VSH_INPUTBUFFER_CONFIG, 0xB, 0xA0000000 | (4 - 1));
    GPUCMD_AddWrite(GPUREG_VSH_NUM_ATTR, 4 - 1);
    perm[0] = 0x3210; /* attribute n -> shader input vn */
    perm[1] = 0;
    GPUCMD_AddIncrementalWrites(GPUREG_VSH_ATTRIBUTES_PERMUTATION_LOW, perm, 2);

    /* Buffer 0 holds all four, in PackedVertex's order: position (0), t
     * (3), texture coordinates (1), brightness (2); the other eleven off. */
    memset(bufs, 0, sizeof bufs);
    bufs[0] = vpa - base;
    bufs[1] = 0x2130;
    bufs[2] = ((u32)sizeof(PackedVertex) << 16) | (4u << 28);
    GPUCMD_AddIncrementalWrites(GPUREG_ATTRIBBUFFER0_OFFSET, bufs, 12 * 3);
    return ipa - base;
}

void gpu_state_draw_elements(int count, u32 index_offset)
{
    GPUCMD_AddMaskedWrite(GPUREG_PRIMITIVE_CONFIG, 0x2, GPU_GEOMETRY_PRIM);
    GPUCMD_AddWrite(GPUREG_RESTART_PRIMITIVE, 1);
    GPUCMD_AddWrite(GPUREG_INDEXBUFFER_CONFIG, index_offset | 0x80000000u); /* 16-bit */
    GPUCMD_AddWrite(GPUREG_NUMVERTICES, (u32)count);
    GPUCMD_AddWrite(GPUREG_VERTEX_OFFSET, 0);
    GPUCMD_AddMaskedWrite(GPUREG_GEOSTAGE_CONFIG, 0x2, 0x100);  /* triangles from a list */
    GPUCMD_AddMaskedWrite(GPUREG_GEOSTAGE_CONFIG2, 0x2, 0x100);
    GPUCMD_AddMaskedWrite(GPUREG_START_DRAW_FUNC0, 0x1, 0);     /* drawing mode */
    GPUCMD_AddWrite(GPUREG_DRAWELEMENTS, 1);
    GPUCMD_AddMaskedWrite(GPUREG_START_DRAW_FUNC0, 0x1, 1);     /* back to setup mode */
    GPUCMD_AddMaskedWrite(GPUREG_GEOSTAGE_CONFIG, 0x2, 0);
    GPUCMD_AddMaskedWrite(GPUREG_GEOSTAGE_CONFIG2, 0x2, 0);
    GPUCMD_AddWrite(GPUREG_VTX_FUNC, 1);                        /* clear post-vertex cache */
    GPUCMD_AddMaskedWrite(GPUREG_PRIMITIVE_CONFIG, 0x8, 0);
    GPUCMD_AddMaskedWrite(GPUREG_PRIMITIVE_CONFIG, 0x8, 0);
}
