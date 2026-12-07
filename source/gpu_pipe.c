#include <3ds.h>

#include "framepipe.h"
#include "gpu.h"
#include "gpu_pipe.h"
#include "gpu_state.h"

/* OPT-3: OVERLAP on the 3DS (gpu_pipe.h); framepipe.c decides, this does. */

#define CLEAR_DEPTH 0 /* as far away as the depth buffer goes */

static FramePipe s_fp;
static u32 *s_cmd[2];    /* linear memory; the second only once OVERLAP is wanted */
static u32 *s_color_buf; /* gpu.c's, VRAM */
static u32 *s_depth_buf;
static u32 *s_list;      /* the held frame's list, its length and clear colour */
static u32 s_words, s_list_clear;
static bool s_water_due; /* the moving water, kept while the GPU drew */
static u64 s_water_ms;
static u64 s_wait;    /* ticks waited for the GPU since gpu_frame_times() */
static u64 s_gpu;     /* the last drawn frame's submit to done */
static u64 s_sent;    /* when the list in flight went */
static volatile u64 s_drawn_at; /* set by the GPU's done event (0: not yet) */
static aptHookCookie s_cookie;
static bool s_hooked;

static void free_mem(void *ctx, void *mem)
{
    (void)ctx;
    linearFree(mem);
}

static void on_p3d(void *arg)
{
    (void)arg;
    s_drawn_at = svcGetSystemTick();
}

/* Wait for the frame in flight; its GPU time from the done event's tick
 * (or the wait's end if the event's callback did not run). */
static void wait_p3d(void)
{
    u64 t0 = svcGetSystemTick(), t1, at;

    gspWaitForP3D();
    t1 = svcGetSystemTick();
    s_wait += t1 - t0;
    at = s_drawn_at;
    s_gpu = (at >= s_sent && at <= t1) ? at - s_sent : t1 - s_sent;
}

/* The GPU is not drawing: what waited for it may go now. */
static void settle(void)
{
    framepipe_release(&s_fp, free_mem, NULL);
    if (s_water_due) {
        s_water_due = false;
        gpu_water_write(s_water_ms);
    }
}

/* Clear colour, then depth: one fill at a time on the first filler.
 * Filling both at once and waiting on PSC1 hung in Azahar (row 1-03). */
static void fills(u32 clear)
{
    u64 t0 = svcGetSystemTick();

    GX_MemoryFill(s_color_buf, clear, s_color_buf + GPU_TOP_W * GPU_TOP_H,
                  GX_FILL_TRIGGER | GX_FILL_32BIT_DEPTH, NULL, 0, NULL, 0);
    gspWaitForPSC0();
    GX_MemoryFill(s_depth_buf, CLEAR_DEPTH, s_depth_buf + GPU_TOP_W * GPU_TOP_H,
                  GX_FILL_TRIGGER | GX_FILL_32BIT_DEPTH, NULL, 0, NULL, 0);
    gspWaitForPSC0();
    s_wait += svcGetSystemTick() - t0;
}

/* The drawn picture into the top screen's current framebuffer. */
static void copy_out(void)
{
    u32 *fb = (u32 *)gfxGetFramebuffer(GFX_TOP, GFX_LEFT, NULL, NULL);
    u64 t0;

    GX_DisplayTransfer(s_color_buf, GX_BUFFER_DIM(GPU_TOP_W, GPU_TOP_H),
                       fb, GX_BUFFER_DIM(GPU_TOP_W, GPU_TOP_H),
                       GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8) |
                       GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGB8));
    t0 = svcGetSystemTick();
    gspWaitForPPF();
    s_wait += svcGetSystemTick() - t0;
}

static void on_apt(APT_HookType hook, void *param)
{
    (void)param;
    if (hook == APTHOOK_ONSUSPEND || hook == APTHOOK_ONSLEEP || hook == APTHOOK_ONEXIT)
        gpu_drain(); /* the HOME Menu, the lid, the end: the GPU left idle */
}

bool gpu_pipe_init(u32 *color, u32 *depth)
{
    framepipe_init(&s_fp);
    s_color_buf = color;
    s_depth_buf = depth;
    s_cmd[0] = linearAlloc(GPU_PIPE_CMD_WORDS * 4);
    return s_cmd[0] != NULL;
}

void gpu_overlap(bool on)
{
    framepipe_want(&s_fp, on);
    if (on && !s_hooked) {
        aptHook(&s_cookie, on_apt, NULL);
        s_hooked = true;
    }
}

void gpu_overlap_stop(void)
{
    framepipe_want(&s_fp, false);
    gpu_drain();
    if (s_hooked)
        aptUnhook(&s_cookie);
    s_hooked = false;
    if (s_cmd[1])
        linearFree(s_cmd[1]);
    s_cmd[1] = NULL;
}

void gpu_sync(void)
{
    if (framepipe_sync(&s_fp))
        wait_p3d();
    settle();
}

void gpu_drain(void)
{
    if (framepipe_drain(&s_fp))
        wait_p3d();
    settle();
}

u32 *gpu_pipe_begin(void)
{
    int half;

    if (s_fp.pending)
        gpu_drain(); /* a list kept but never presented: not shown */
    if (s_fp.want && !s_cmd[1])
        s_cmd[1] = linearAlloc(GPU_PIPE_CMD_WORDS * 4);
    framepipe_begin(&s_fp, s_cmd[1] != NULL);
    half = framepipe_half(&s_fp);
    return s_cmd[half > 0 ? 1 : 0];
}

void gpu_pipe_end(u32 *list, u32 words, u32 clear, bool now)
{
    unsigned act = framepipe_end(&s_fp, now);
    u64 t0;

    if (act & FRAMEPIPE_HOLD) {
        s_list = list;
        s_words = words;
        s_list_clear = clear;
        return;
    }
    if (act & FRAMEPIPE_DROP)
        wait_p3d(); /* the frame in flight: drawn, not shown */
    settle();
    fills(clear);
    s_sent = svcGetSystemTick();
    GX_ProcessCommandList(list, words * 4, GX_CMDLIST_FLUSH);
    t0 = svcGetSystemTick();
    gspWaitForP3D();
    s_gpu = svcGetSystemTick() - s_sent;
    s_wait += svcGetSystemTick() - t0;
    copy_out();
}

unsigned gpu_present(void)
{
    unsigned act = framepipe_present(&s_fp), out = 0;

    if (act & FRAMEPIPE_WAIT)
        wait_p3d();
    if (act & FRAMEPIPE_COPY) {
        copy_out();
        out |= GPU_SHOWN;
    }
    if (act & (FRAMEPIPE_WAIT | FRAMEPIPE_COPY))
        settle();
    if (act & FRAMEPIPE_SUBMIT) {
        fills(s_list_clear);
        s_drawn_at = 0;
        gspSetEventCallback(GSPGPU_EVENT_P3D, on_p3d, NULL, true);
        s_sent = svcGetSystemTick();
        GX_ProcessCommandList(s_list, s_words * 4, GX_CMDLIST_FLUSH);
        out |= GPU_SENT;
    }
    if (act & FRAMEPIPE_SWAP_TOP)
        out |= GPU_SWAP_TOP;
    return out;
}

bool gpu_frame_held(void)
{
    return s_fp.pending;
}

bool gpu_pipe_water_later(u64 ms)
{
    if (!s_fp.inflight || s_fp.waited)
        return false; /* the GPU reads no texture now */
    s_water_due = true;
    s_water_ms = ms;
    return true;
}

void gpu_free_later(void *mem)
{
    if (!mem)
        return;
    switch (framepipe_later(&s_fp, mem)) {
    case FRAMEPIPE_FREE_NOW:
        linearFree(mem);
        break;
    case FRAMEPIPE_FREE_FULL: /* no room to keep it: wait, free the old ones, keep it */
        gpu_drain();
        if (framepipe_later(&s_fp, mem) != FRAMEPIPE_FREE_HELD)
            linearFree(mem);
        break;
    default:
        break;
    }
}

int gpu_frame_half(void)
{
    return framepipe_half(&s_fp);
}

void *gpu_frame_mem(FrameMem *m, size_t bytes)
{
    int half = framepipe_half(&s_fp);

    if (half < 0)
        return NULL;
    if (!m->p[half])
        m->p[half] = linearAlloc(bytes);
    return m->p[half];
}

void gpu_frame_mem_free(FrameMem *m)
{
    gpu_free_later(m->p[0]);
    gpu_free_later(m->p[1]);
    m->p[0] = m->p[1] = NULL;
}

void gpu_frame_times(u64 *wait, u64 *gpu)
{
    *wait = s_wait;
    *gpu = s_gpu;
    s_wait = 0;
}

void gpu_pipe_exit(void)
{
    gpu_overlap_stop();
    s_fp.done = s_fp.closed; /* nothing is drawing: everything held goes */
    framepipe_release(&s_fp, free_mem, NULL);
    if (s_cmd[0])
        linearFree(s_cmd[0]);
    s_cmd[0] = NULL;
}
