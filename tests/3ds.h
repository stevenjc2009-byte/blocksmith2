#ifndef MEDIT_FAKE_3DS_H
#define MEDIT_FAKE_3DS_H

/* medit-: a host stand-in for the bits of libctru that source/meshes.c and
 * source/meshes_job.c use, so test_mesh_edit.c can run the game's own
 * meshes.c on the PC. Every clock read moves 7 ms on: a frame's budget
 * (meshes_job.c) lets exactly one piece of a job run. */

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#ifdef GPU_FAKE /* OPT-2: test_gpu_state.c */
#include "gpu_fake.h"
#endif

#define SYSCLOCK_ARM11 268111856u

static uint64_t g_medit_tick;

static inline uint64_t svcGetSystemTick(void)
{
    g_medit_tick += (uint64_t)SYSCLOCK_ARM11 / 1000u * 7u;
    return g_medit_tick;
}

static inline uint64_t osGetTime(void)
{
    return 0;
}

static inline void linearFree(void *p)
{
    free(p);
}

static inline void *linearAlloc(size_t n)
{
    return malloc(n);
}

static inline size_t linearSpaceFree(void)
{
    return (size_t)64 << 20;
}

/* OPT-3: gpu_pipe.h with OVERLAP off: nothing in flight, freed at once. */
static inline void gpu_sync(void)
{
}

static inline void gpu_free_later(void *p)
{
    free(p);
}

static inline int GSPGPU_FlushDataCache(const void *p, size_t n)
{
    (void)p;
    (void)n;
    return 0;
}

#endif
