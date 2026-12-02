#ifndef GPU_FAKE_H
#define GPU_FAKE_H

/* OPT-2 (12-02): a host stand-in for the bits of libctru's GPU interface
 * that source/gpu_state_input.c and source/gpu_state_pack.c use, so
 * tests/test_gpu_state.c can run them on the PC and read the command words
 * they make. The GPUCMD_ macros are libctru's (gpu.h); GPUCMD_Add() itself
 * is the test's, recording each command. Register numbers are libctru's. */

#include <stdbool.h>
#include <stdint.h>

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef int8_t s8;

void GPUCMD_Add(u32 header, const u32 *param, u32 paramlength);

#define GPUCMD_HEADER(incremental, mask, reg) \
    (((u32)(incremental) << 31) | (((u32)(mask) & 0xF) << 16) | ((u32)(reg) & 0x3FF))
#define GPUCMD_AddSingleParam(header, param) GPUCMD_Add((header), (u32[]){ (u32)(param) }, 1)
#define GPUCMD_AddMaskedWrite(reg, mask, val) GPUCMD_AddSingleParam(GPUCMD_HEADER(0, (mask), (reg)), (val))
#define GPUCMD_AddWrite(reg, val) GPUCMD_AddMaskedWrite((reg), 0xF, (val))
#define GPUCMD_AddMaskedWrites(reg, mask, vals, num) GPUCMD_Add(GPUCMD_HEADER(0, (mask), (reg)), (vals), (num))
#define GPUCMD_AddWrites(reg, vals, num) GPUCMD_AddMaskedWrites((reg), 0xF, (vals), (num))
#define GPUCMD_AddMaskedIncrementalWrites(reg, mask, vals, num) \
    GPUCMD_Add(GPUCMD_HEADER(1, (mask), (reg)), (vals), (num))
#define GPUCMD_AddIncrementalWrites(reg, vals, num) GPUCMD_AddMaskedIncrementalWrites((reg), 0xF, (vals), (num))

u32 osConvertVirtToPhys(const void *addr);

#define GPUREG_ATTRIBBUFFERS_LOC 0x0200
#define GPUREG_ATTRIBBUFFERS_FORMAT_LOW 0x0201
#define GPUREG_ATTRIBBUFFER0_OFFSET 0x0203
#define GPUREG_INDEXBUFFER_CONFIG 0x0227
#define GPUREG_NUMVERTICES 0x0228
#define GPUREG_GEOSTAGE_CONFIG 0x0229
#define GPUREG_VERTEX_OFFSET 0x022A
#define GPUREG_DRAWARRAYS 0x022E
#define GPUREG_DRAWELEMENTS 0x022F
#define GPUREG_VTX_FUNC 0x0231
#define GPUREG_VSH_NUM_ATTR 0x0242
#define GPUREG_START_DRAW_FUNC0 0x0245
#define GPUREG_GEOSTAGE_CONFIG2 0x0253
#define GPUREG_PRIMITIVE_CONFIG 0x025E
#define GPUREG_RESTART_PRIMITIVE 0x025F
#define GPUREG_VSH_INPUTBUFFER_CONFIG 0x02B9
#define GPUREG_VSH_ATTRIBUTES_PERMUTATION_LOW 0x02BB
#define GPUREG_VSH_FLOATUNIFORM_CONFIG 0x02C0
#define GPUREG_VSH_FLOATUNIFORM_DATA 0x02C1

typedef enum { GPU_BYTE = 0, GPU_UNSIGNED_BYTE = 1, GPU_SHORT = 2, GPU_FLOAT = 3 } GPU_FORMATS;
#define GPU_ATTRIBFMT(i, n, f) (((((n) - 1) << 2) | ((f) & 3)) << ((i) * 4))

typedef enum { GPU_TRIANGLES = 0x0000, GPU_GEOMETRY_PRIM = 0x0300 } GPU_Primitive_t;

#endif
