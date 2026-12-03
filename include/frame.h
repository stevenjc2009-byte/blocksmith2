#ifndef FRAME_H
#define FRAME_H

#include <3ds.h>

#include "fps.h"

/* The end of each frame, on the new-world screen and while playing. 3DS
 * calls, so not in the PC tests. */

/* Hand the frame over, then wait for screen refreshes until the second one
 * since the last frame's wait: 30 frames a second. */
void frame_end(FpsCounter *fps, u64 *paced);

/* OPT-6 (12-02): the crosshair (crosshair_mesh.h), drawn by the GPU over
 * everything: call it last, between gpu_frame_begin() and gpu_frame_end().
 * It leaves the light at 1 and the fog off. */
void frame_crosshair(void);

/* Any achievement's banner (row 7-07, achieve_draw.h), drawn by the CPU
 * straight into the top screen's picture after the GPU has copied the
 * frame there; with no banner the picture is not touched. The 3DS keeps
 * that picture standing on its side: gfxGetFramebuffer() calls the top
 * screen 240 wide and 400 tall, so they are passed swapped. Its cache lines
 * are thrown away first (the GPU wrote the memory behind the CPU's back,
 * and an old line written back would put last frame's pixels over this
 * one), then written out. */
void frame_banner(void);

/* LIGHT-19: the red hurt flash (hurtflash.h) of strength `level` laid over
 * the top screen's picture the same way; level 0 (the usual) touches nothing. */
void frame_hurt(float level);

/* The crosshair's memory. */
void frame_exit(void);

#endif
