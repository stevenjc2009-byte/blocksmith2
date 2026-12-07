#include <stdio.h>
#include <string.h>

#include "font.h"
#include "fps.h"
#include "survival.h"
#include "hud.h"
#include "maptab.h"
#include "test.h"

/* PERF-1: the stats line under the FPS counter: what it says, that it
 * changes only when a count finishes, and that the longest frame is the
 * longest frame. */

#define SEC ((uint64_t)FPS_TICKS_PER_SEC)
#define MS(n) (SEC * (n) / 1000)

static void test_text(void)
{
    FpsStats st = { 42, 49, 12, 33, 0, 0 };
    char t[FPS_STATS_LEN];

    fps_stats_text(&st, t);
    CHECK_EQ_INT(strcmp(t, "42C 49M 12MB 33MS C0 G0"), 0);
    st.cpu_ms = 25; /* OPT-3: the CPU's and the GPU's own ms a frame */
    st.gpu_ms = 18;
    fps_stats_text(&st, t);
    CHECK_EQ_INT(strcmp(t, "42C 49M 12MB 33MS C25 G18"), 0);
    st = (FpsStats){ 5000, -3, 400, 99999, 1234, -5 }; /* cut to what fits, never wider than the buffer */
    fps_stats_text(&st, t);
    CHECK_EQ_INT(strcmp(t, "999C 0M 99MB 999MS C999 G0"), 0);
    st.gpu_ms = 5000;
    fps_stats_text(&st, t);
    CHECK_EQ_INT(strcmp(t, "999C 0M 99MB 999MS C999 G999"), 0);
    CHECK_EQ_INT((int)strlen(t) < FPS_STATS_LEN, 1);
    CHECK_EQ_INT(FPS_BOX_X + font_text_width(t, FPS_SCALE) + 2 * FPS_STATS_PAD <= 320, 1);
    st = (FpsStats){ 7, 8, 9, 0, 5, 6 }; /* no count finished yet: nothing */
    fps_stats_text(&st, t);
    CHECK_EQ_INT(t[0], 0);
}

/* 33 ms frames, with sampled numbers changing every frame; one frame of 120 ms. */
static void test_counter(void)
{
    FpsCounter c;
    uint64_t t = 1000;
    int k;

    fps_init(&c, t);
    CHECK_EQ_INT(c.stats.worst_ms, 0);
    for (k = 0; k < 20; k++) { /* 20 frames, 0.66 s: no count yet */
        t += MS(33);
        fps_sample(&c, 10 + k, 20 + k, 30);
        fps_frame(&c, t);
    }
    CHECK_EQ_INT(c.stats.worst_ms, 0);
    CHECK_EQ_INT(c.stats.chunks, 0); /* mid-count samples are not shown */
    t += MS(120);
    fps_sample(&c, 77, 88, 21);
    fps_frame(&c, t);
    for (k = 0; k < 12; k++) { /* past one second: the count finishes */
        t += MS(33);
        fps_sample(&c, 50, 60, 20);
        fps_frame(&c, t);
        if (c.stats.worst_ms)
            break;
    }
    CHECK_EQ_INT(c.stats.worst_ms >= 119 && c.stats.worst_ms <= 121, 1);
    CHECK_EQ_INT(c.stats.chunks, 50); /* what was sampled at the frame that finished it */
    CHECK_EQ_INT(c.stats.meshes, 60);
    CHECK_EQ_INT(c.stats.free_mb, 20);
    /* The next count's longest frame is its own, not the old 120. */
    for (k = 0; k < 40; k++) {
        t += MS(33);
        fps_frame(&c, t);
    }
    CHECK_EQ_INT(c.stats.worst_ms >= 32 && c.stats.worst_ms <= 34, 1);
}

/* Drawn: a box between the buttons and the hearts (v0.3.1 drew it over MAP
 * and CRAFT, with small letters the font has not got); nothing while empty. */
static void test_draw(void)
{
    static unsigned char buf[320 * 240 * 3], none[320 * 240 * 3];
    FpsStats st = { 42, 49, 12, 33, 25, 18 };
    int i, grey_rows = 0, y;
    char t[FPS_STATS_LEN];

    fps_stats_draw_bgr8(buf, 320, 240, &(FpsStats){ 0 }, false, false);
    CHECK_EQ_INT(memcmp(buf, none, sizeof buf), 0);
    fps_stats_draw_bgr8(buf, 320, 240, &st, false, false);
    CHECK_EQ_INT(memcmp(buf, none, sizeof buf) != 0, 1);
    for (y = 0; y < 240; y++) {
        for (i = 0; i < 320; i++)
            if (buf[(i * 240 + y) * 3] == FPS_BOX_GREY)
                break;
        grey_rows += i < 320 ? 1 : 0;
    }
    CHECK_EQ_INT(grey_rows, 11);
    for (y = 0; y < 240; y++)
        for (i = 0; i < 320; i++)
            if (buf[(i * 240 + 239 - y) * 3] != 0) {
                g_checks++;
                if (y < MAP_TAB_Y + MAP_TAB_H || y >= HUD_Y) {
                    g_fails++;
                    printf("FAIL stats line pixel at %d, %d\n", i, y);
                }
            }
    fps_stats_text(&st, t);
    for (i = 0; t[i]; i++)
        CHECK_EQ_INT(t[i] == ' ' || font_glyph_index(t[i]) >= 0, 1);
}

/* OPT-3: the CPU's and the GPU's ms, the mean over a count's frames. */
static void test_work(void)
{
    FpsCounter c;
    uint64_t t = 1000;
    int k;

    fps_init(&c, t);
    for (k = 0; k < 31; k++) {
        fps_work(&c, MS(20), MS(10));
        t += MS(33);
        fps_frame(&c, t);
    }
    CHECK_EQ_INT(c.stats.cpu_ms, 20);
    CHECK_EQ_INT(c.stats.gpu_ms, 10);
    CHECK_EQ_INT(c.stats.worst_ms > 0, 1);
    for (k = 0; k < 31; k++) { /* the next count's own: 10 and 30 by turns, 5 and 25 */
        fps_work(&c, MS(k & 1 ? 30 : 10), MS(k & 1 ? 25 : 5));
        t += MS(33);
        fps_frame(&c, t);
        if (k == 29)
            CHECK_EQ_INT(c.stats.cpu_ms, 20); /* not yet: the last count's still */
    }
    CHECK_EQ_INT(c.stats.cpu_ms >= 19 && c.stats.cpu_ms <= 21, 1);
    CHECK_EQ_INT(c.stats.gpu_ms >= 14 && c.stats.gpu_ms <= 16, 1);
    for (k = 0; k < 31; k++) { /* none told: 0, not the old ones */
        t += MS(33);
        fps_frame(&c, t);
    }
    CHECK_EQ_INT(c.stats.cpu_ms, 0);
    CHECK_EQ_INT(c.stats.gpu_ms, 0);
}

/* The row over the hearts is the armor's (left) and the air bubbles'
 * (right): the stats line takes whichever end is free, or stays away. */
static void test_rows(void)
{
    static unsigned char buf[320 * 240 * 3], armor[320 * 240 * 3], air[320 * 240 * 3];
    FpsStats st = { 999, 999, 99, 999, 999, 999 };
    Survival s;
    int i, hit = 0;

    survival_init(&s, 64.0f);
    s.air = SURVIVAL_AIR_S / 2;
    hud_armor_draw_bgr8(armor, 320, 240, 2 * HUD_ARMOR_ICONS);
    memcpy(buf, armor, sizeof buf);
    fps_stats_draw_bgr8(buf, 320, 240, &st, true, false);
    CHECK_EQ_INT(memcmp(buf, armor, sizeof buf) != 0, 1); /* still drawn */
    for (i = 0; i < (int)sizeof buf; i++)
        hit += armor[i] != 0 && buf[i] != armor[i];
    CHECK_EQ_INT(hit, 0);
    memcpy(buf, armor, sizeof buf);
    fps_stats_draw_bgr8(buf, 320, 240, &st, true, true);
    CHECK_EQ_INT(memcmp(buf, armor, sizeof buf), 0);
    hud_draw_bgr8(air, 320, 240, &s);
    memcpy(buf, air, sizeof buf);
    fps_stats_draw_bgr8(buf, 320, 240, &st, false, true);
    CHECK_EQ_INT(memcmp(buf, air, sizeof buf) != 0, 1);
    for (i = 0, hit = 0; i < (int)sizeof buf; i++)
        hit += air[i] != 0 && buf[i] != air[i];
    CHECK_EQ_INT(hit, 0);
}

void test_fps_stats(void)
{
    test_rows();
    test_text();
    test_work();
    test_counter();
    test_draw();
}
