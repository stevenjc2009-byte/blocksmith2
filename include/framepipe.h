#ifndef FRAMEPIPE_H
#define FRAMEPIPE_H

#include <stdbool.h>
#include <stdint.h>

/* OPT-3 (v0.4.0): OVERLAP, the CPU making the next frame while the GPU
 * draws the last. Which buffers a frame writes, when the GPU must be
 * waited for and when memory the GPU reads may be freed. Pure C, no 3DS
 * calls, so the PC tests can run it; gpu_pipe.c does what it says.
 *
 * Frames are numbered from 0 as their command lists close. With OVERLAP
 * off every frame is drawn, copied and waited for in gpu_frame_end(), as
 * before OPT-3: one set of buffers (half 0), memory freed at once. With it
 * on, a frame's list is held at gpu_frame_end() and handed to the GPU at
 * frame_end() just after the last frame's draw has been waited for and
 * copied to the screen; so while the CPU makes frame n the GPU draws frame
 * n - 1, from the other half of every per-frame buffer and command list.
 * Memory the GPU may still read is freed only once the frames that may
 * read it are drawn. */

#define FRAMEPIPE_HELD_MAX 1024 /* frees waiting for the GPU at most */

/* framepipe_end()'s answer. */
#define FRAMEPIPE_DROP 1u /* wait for the frame the GPU draws; its picture is not shown */
#define FRAMEPIPE_NOW 2u  /* draw, copy and wait for this frame now, as with OVERLAP off */
#define FRAMEPIPE_HOLD 4u /* keep the list: framepipe_present() hands it over */

/* framepipe_present()'s answer, done in this order. */
#define FRAMEPIPE_WAIT 1u     /* wait for the frame the GPU draws */
#define FRAMEPIPE_COPY 2u     /* copy its picture to the top screen */
#define FRAMEPIPE_SUBMIT 4u   /* hand the held list to the GPU, not waited for */
#define FRAMEPIPE_SWAP_TOP 8u /* the top screen has a new picture to show */

/* framepipe_later()'s answer. */
enum { FRAMEPIPE_FREE_NOW, FRAMEPIPE_FREE_HELD, FRAMEPIPE_FREE_FULL };

typedef struct {
    bool want;     /* the setting */
    bool on;       /* in force: changes only where nothing is in flight */
    bool building; /* between framepipe_begin() and framepipe_end() */
    bool pending;  /* a held list not yet handed over */
    bool inflight; /* a list handed over, its picture not yet copied */
    bool waited;   /* ...and already waited for (framepipe_sync()) */
    bool fresh;    /* a frame drawn now since the last present: the top has a new picture */
    uint32_t closed; /* lists closed; the frame being made is number closed */
    uint32_t fly;    /* the frame in flight, while inflight */
    uint32_t done;   /* frames 0 .. done - 1 are drawn */
    int held_n;
    void *held[FRAMEPIPE_HELD_MAX];
    uint32_t tag[FRAMEPIPE_HELD_MAX]; /* the last frame that may read held[i] */
} FramePipe;

void framepipe_init(FramePipe *p);

/* The setting. It comes in at the next framepipe_begin() (on) or the next
 * framepipe_end() (off: the frame in flight is dropped first). */
void framepipe_want(FramePipe *p, bool on);

/* A frame's list starts. ok: the second set's command list could be made
 * (the 3DS side); without it OVERLAP stays off. */
void framepipe_begin(FramePipe *p, bool ok);

/* Which set of per-frame buffers the frame being made writes: 0 with
 * OVERLAP off, else the frame's number's last bit, so never the set the
 * frame in flight reads; -1 (none) while a list is held, as both sets are
 * then in use. */
int framepipe_half(const FramePipe *p);

/* The frame's list is closed; now: it must be drawn now (photo mode).
 * FRAMEPIPE_HOLD, or FRAMEPIPE_NOW with FRAMEPIPE_DROP first when a frame
 * was in flight. */
unsigned framepipe_end(FramePipe *p, bool now);

/* At frame_end(), before the screens swap: what to do (FRAMEPIPE_WAIT,
 * _SUBMIT, _SWAP_TOP). With OVERLAP off and nothing held or in flight
 * only FRAMEPIPE_SWAP_TOP, as before OPT-3. */
unsigned framepipe_present(FramePipe *p);

/* Memory or the texture is wanted at once: true if the caller must wait
 * for the frame in flight's draw. Its picture is still copied at the next
 * framepipe_present(). */
bool framepipe_sync(FramePipe *p);

/* Wait for whatever the GPU may be drawing and show none of it (exit,
 * HOME, the lid): true if the caller must wait for the frame in flight.
 * A held list is dropped; afterwards every frame closed counts as drawn,
 * and with the setting off OVERLAP is off. */
bool framepipe_drain(FramePipe *p);

/* Memory the GPU may read is to be freed: FRAMEPIPE_FREE_NOW (free it),
 * _HELD (kept here until the frames that may read it are drawn) or _FULL
 * (no room: drain, release, then free it). Always _NOW with OVERLAP off. */
int framepipe_later(FramePipe *p, void *mem);

/* Frees (by fn) what is held and no frame still to be drawn may read; the
 * number freed. */
int framepipe_release(FramePipe *p, void (*fn)(void *ctx, void *mem), void *ctx);

#endif
