#ifndef GPU_PIPE_H
#define GPU_PIPE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* OPT-3 (v0.4.0): OVERLAP, the CPU making the next frame while the GPU
 * draws the last (framepipe.h says which frame does what; this does it on
 * the 3DS). With the setting off every call here does what the game did
 * before OPT-3: gpu_frame_end() draws, copies and waits, and memory is
 * freed at once.
 *
 * With it on, gpu_frame_end() keeps the frame's command list; frame_end()
 * calls gpu_present(), which waits for the last frame's draw, copies its
 * picture to the top screen and hands the kept list to the GPU without
 * waiting. So the top screen shows a picture a frame late, and anything
 * the GPU reads must stay as it is until the frame that reads it is drawn:
 * per-frame vertices are written into one of two sets (FrameMem), memory
 * is freed through gpu_free_later(), the moving water and the block
 * picture wait for the GPU (gpu_sync()). */

/* The setting, each frame of play; it comes in between frames. */
void gpu_overlap(bool on);

/* Leaving play: OVERLAP off, nothing left in flight, its second command
 * list freed. */
void gpu_overlap_stop(void);

/* Wait for the GPU's draw of the frame in flight (if any), so memory and
 * the texture it reads may change; its picture is still shown. */
void gpu_sync(void);

/* Wait for whatever the GPU is drawing and show none of it (HOME, the lid,
 * a full list of frees). */
void gpu_drain(void);

/* gpu_present()'s answer: bits. */
#define GPU_SHOWN 1u    /* the last frame's picture was copied to the top screen: draw its overlays */
#define GPU_SWAP_TOP 2u /* the top screen has a new picture: swap it */
#define GPU_SENT 4u     /* the frame just made went to the GPU: its overlays wait a frame */

/* At frame_end(), before the screens swap. With OVERLAP off: GPU_SWAP_TOP. */
unsigned gpu_present(void);

/* As gpu_frame_end(), but the frame is drawn and copied now whatever the
 * setting (photo mode reads the picture straight after). */
void gpu_frame_end_now(void);

/* The last gpu_frame_end() kept its list: the CPU's overlays for it
 * (hurt flash, banner) go on at gpu_present(), not now. */
bool gpu_frame_held(void);

/* Linear memory the GPU may have read is no longer wanted: freed now with
 * OVERLAP off, else once no frame still to be drawn may read it. */
void gpu_free_later(void *mem);

/* Per-frame vertices: two sets with OVERLAP on, the one the frame being
 * made writes from gpu_frame_mem() (made on first use; NULL if there is no
 * memory, then the thing is not drawn). With OVERLAP off always set 0, as
 * the one buffer before OPT-3. */
typedef struct {
    void *p[2];
} FrameMem;

void *gpu_frame_mem(FrameMem *m, size_t bytes);

/* Which set this frame writes (0 or 1; -1: none, a list is held). */
int gpu_frame_half(void);

/* Both sets, through gpu_free_later(). */
void gpu_frame_mem_free(FrameMem *m);

/* Since the last call: the ticks the CPU spent waiting for the GPU; and the
 * GPU's time for the last frame drawn (submit to done). PERF-1's C and G. */
void gpu_frame_times(uint64_t *wait, uint64_t *gpu);

/* gpu.c's side (not for the rest of the game). */
bool gpu_pipe_init(uint32_t *color, uint32_t *depth);
uint32_t *gpu_pipe_begin(void); /* the command buffer for the frame being made */
#define GPU_PIPE_CMD_WORDS 0x8000
void gpu_pipe_end(uint32_t *list, uint32_t words, uint32_t clear, bool now);
bool gpu_pipe_water_later(uint64_t ms); /* true: kept until the GPU is done */
void gpu_water_write(uint64_t ms);      /* gpu.c: the water written now */
void gpu_pipe_exit(void);

#endif
