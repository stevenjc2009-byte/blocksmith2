#include "fps.h"

#include <stdio.h>
#include <string.h>

#include "font.h"
#include "framebuffer.h"

bool fps_pace_done(uint64_t last, uint64_t now)
{
    return now - last >= (uint64_t)FPS_REFRESH_TICKS * 3 / 2;
}

void fps_init(FpsCounter *c, uint64_t now)
{
    c->start = now;
    c->frames = 0;
    c->shown = 0;
    c->prev = now;
    c->worst = 0;
    memset(&c->now, 0, sizeof c->now);
    memset(&c->stats, 0, sizeof c->stats);
}

void fps_sample(FpsCounter *c, int chunks, int meshes, int free_mb)
{
    c->now.chunks = chunks;
    c->now.meshes = meshes;
    c->now.free_mb = free_mb;
}

void fps_frame(FpsCounter *c, uint64_t now)
{
    uint64_t span = now - c->start;

    c->frames++;
    if (now - c->prev > c->worst)
        c->worst = now - c->prev;
    c->prev = now;
    if (span < FPS_TICKS_PER_SEC)
        return;
    c->stats = c->now;
    c->stats.worst_ms = (int)((c->worst * 1000 + FPS_TICKS_PER_SEC / 2) / FPS_TICKS_PER_SEC);
    if (c->stats.worst_ms < 1)
        c->stats.worst_ms = 1; /* a finished count is never all zero */
    c->worst = 0;
    c->shown = (int)(((uint64_t)c->frames * FPS_TICKS_PER_SEC + span / 2) / span);
    c->start = now;
    c->frames = 0;
}

void fps_text(int shown, char out[FPS_TEXT_LEN])
{
    const char *tail = " FPS";
    int i;

    if (shown > 99)
        shown = 99;
    if (shown <= 0) {
        out[0] = '-';
        out[1] = '-';
    } else {
        out[0] = shown >= 10 ? (char)('0' + shown / 10) : ' ';
        out[1] = (char)('0' + shown % 10);
    }
    for (i = 0; tail[i]; i++)
        out[2 + i] = tail[i];
    out[2 + i] = '\0';
}

void fps_draw_bgr8(unsigned char *buf, int w, int h, int shown)
{
    char text[FPS_TEXT_LEN];
    int bw, bh, x, y;

    fps_text(shown, text);
    bw = font_text_width(text, FPS_SCALE) + 2 * FPS_PAD;
    bh = FONT_H * FPS_SCALE + 2 * FPS_PAD;
    for (x = 0; x < bw; x++)
        for (y = 0; y < bh; y++)
            fb_put_bgr8(buf, w, h, FPS_BOX_X + x, FPS_BOX_Y + y, FPS_BOX_GREY, FPS_BOX_GREY,
                        FPS_BOX_GREY);
    font_draw_bgr8(buf, w, h, FPS_BOX_X + FPS_PAD, FPS_BOX_Y + FPS_PAD, text, FPS_SCALE, 255, 255,
                   255);
}

static int cut(int v, int top)
{
    return v < 0 ? 0 : v > top ? top : v;
}

void fps_stats_text(const FpsStats *st, char out[FPS_STATS_LEN])
{
    if (st->worst_ms <= 0) {
        out[0] = '\0';
        return;
    }
    snprintf(out, FPS_STATS_LEN, "%dc %dm %dMB %dms", cut(st->chunks, 999), cut(st->meshes, 999),
             cut(st->free_mb, 99), cut(st->worst_ms, 999));
}

void fps_stats_draw_bgr8(unsigned char *buf, int w, int h, const FpsStats *st)
{
    char text[FPS_STATS_LEN];
    int bw, bh, x, y, top = FPS_BOX_Y + FONT_H * FPS_SCALE + 2 * FPS_PAD + 2;

    fps_stats_text(st, text);
    if (!text[0])
        return;
    bw = font_text_width(text, FPS_SCALE) + 2 * FPS_PAD;
    bh = FONT_H * FPS_SCALE + 2 * FPS_PAD;
    for (x = 0; x < bw; x++)
        for (y = 0; y < bh; y++)
            fb_put_bgr8(buf, w, h, FPS_BOX_X + x, top + y, FPS_BOX_GREY, FPS_BOX_GREY, FPS_BOX_GREY);
    font_draw_bgr8(buf, w, h, FPS_BOX_X + FPS_PAD, top + FPS_PAD, text, FPS_SCALE, 255, 255, 255);
}
