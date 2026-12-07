#ifndef FPS_H
#define FPS_H

#include <stdbool.h>
#include <stdint.h>

/* Frame pacing and the frame-rate counter (roadmap row 1-11). Pure C, no
 * 3DS calls, so the PC tests can run it.
 *
 * Times are 3DS system ticks (svcGetSystemTick(): SYSCLOCK_ARM11 a second).
 * The screens refresh about 59.83 times a second. The game hands over a
 * new picture every second refresh, so it runs at 30 frames a second, the
 * same on Old and New 3DS, as long as a frame's work takes under two
 * refreshes. */
#define FPS_TICKS_PER_SEC 268111856u /* SYSCLOCK_ARM11 */
#define FPS_REFRESH_TICKS 4481153u   /* one screen refresh: FPS_TICKS_PER_SEC / 59.831 */

/* After a frame's picture is handed over, the game waits for screen
 * refreshes until this is true: one and a half refreshes or more since the
 * last frame's wait ended (time last), so the wait ends on the second
 * refresh, not the first. A frame whose work ran past two refreshes ends
 * on the next one after that. */
bool fps_pace_done(uint64_t last, uint64_t now);

/* PERF-1: what the counter box also shows (SHOW FPS): chunks drawn, meshes
 * held, linear memory free (MB, what the meshes are made in) and the longest
 * frame, in ms; OPT-3: and the CPU's and the GPU's own ms a frame, the mean
 * over the count (fps_work()). They change only when a count finishes (once a second, as
 * the number does), so the bottom screen is not redrawn for them every
 * frame (bottom_dirty.h). All zero until the first count has finished. */
typedef struct {
    int chunks, meshes, free_mb, worst_ms;
    int cpu_ms, gpu_ms; /* OPT-3: 0 when none was told */
} FpsStats;

typedef struct {
    uint64_t start; /* when the current count began */
    int frames;     /* frames since then */
    int shown;      /* frames a second over the last count; 0 until one has finished */
    uint64_t prev;  /* the previous frame's end */
    uint64_t worst; /* the longest frame in this count, ticks */
    FpsStats now;   /* the latest fps_sample() */
    FpsStats stats; /* now, and worst, as the last count finished */
    uint64_t cpu, gpu; /* OPT-3: fps_work()'s, summed over this count */
    int works;         /* and how many */
} FpsCounter;

void fps_init(FpsCounter *c, uint64_t now);

/* A frame ended at time now. Once a second or more has passed since the
 * count began, shown becomes the frames a second over that time, rounded,
 * and a new count begins at now. */
void fps_frame(FpsCounter *c, uint64_t now);

/* The game's latest numbers (any frame; the last before a count finishes is
 * the one shown). Values are kept as given. */
void fps_sample(FpsCounter *c, int chunks, int meshes, int free_mb);

/* OPT-3: one frame's CPU time (the frame's span less its waits for the GPU)
 * and GPU time (filling, drawing and copying), in ticks. */
void fps_work(FpsCounter *c, uint64_t cpu, uint64_t gpu);

/* The stats line: "42C 49M 12MB 33MS C25 G18" (each number cut to 999, 999,
 * 99, 999, 999, 999; OPT-3: C the CPU's ms, G the GPU's); empty until the
 * first count has finished (stats.worst_ms 0). */
#define FPS_STATS_LEN 32
void fps_stats_text(const FpsStats *st, char out[FPS_STATS_LEN]);

/* The counter's words: "30 FPS"; " 7 FPS" under ten; "99 FPS" for 99 and
 * up; "-- FPS" before the first count has finished (shown 0). */
#define FPS_TEXT_LEN 7 /* 6 letters and the end mark */
void fps_text(int shown, char out[FPS_TEXT_LEN]);

/* The counter in the top-left corner of the bottom screen: a dark grey box
 * with the words in white at twice the font's size. Sizes as for
 * fb_put_bgr8() (the bottom screen is 320 wide, 240 tall). */
#define FPS_BOX_X 4
#define FPS_BOX_Y 4
#define FPS_SCALE 1 /* row 7-04: small, so the MAP tab fits beside it */
#define FPS_PAD 4
#define FPS_BOX_GREY 24
void fps_draw_bgr8(unsigned char *buf, int w, int h, int shown);

/* The stats line (fps_stats_text) in the same kind of box, in the free rows
 * between the buttons (y 6 .. 33) and the hearts (y 46 on), so it covers
 * neither. The armor (left) and the air bubbles (right) use the same rows:
 * with armor_row the line sits at the right end instead, and with both it
 * stays away. Draws nothing while the line is empty. */
#define FPS_STATS_Y 34
#define FPS_STATS_PAD 2
#define FPS_STATS_H (FONT_H * FPS_SCALE + 2 * FPS_STATS_PAD) /* 11: y 34 .. 44 */
void fps_stats_draw_bgr8(unsigned char *buf, int w, int h, const FpsStats *st, bool armor_row, bool bubble_row);

#endif
