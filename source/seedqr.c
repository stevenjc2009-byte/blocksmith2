#include "seedqr.h"

#include <string.h>

#include "font.h"
#include "framebuffer.h"
#include "newworld.h"
#include "qr.h"
#include "settings.h"

#define TEXT_SCALE 2
#define PREFIX_LEN 8 /* strlen(SEEDQR_PREFIX) */

void seedqr_payload(uint32_t seed, char text[SEEDQR_PAYLOAD_SIZE])
{
    memcpy(text, SEEDQR_PREFIX, PREFIX_LEN);
    seed_to_text(seed, text + PREFIX_LEN);
}

bool seedqr_parse(const char *text, size_t len, uint32_t *seed)
{
    size_t i = PREFIX_LEN;
    bool neg;
    int64_t v = 0;

    if (len < PREFIX_LEN + 1 || len > PREFIX_LEN + SEED_TEXT_SIZE - 1 ||
        memcmp(text, SEEDQR_PREFIX, PREFIX_LEN) != 0)
        return false;
    neg = text[i] == '-';
    if (neg)
        i++;
    if (i == len)
        return false;
    if (text[i] == '0' && (len - i > 1 || neg)) /* "007", "-0": not what seed_to_text() writes */
        return false;
    for (; i < len; i++) {
        if (text[i] < '0' || text[i] > '9')
            return false;
        v = v * 10 + (text[i] - '0');
    }
    if (neg ? v > 2147483648LL : v > 2147483647LL)
        return false;
    *seed = (uint32_t)(neg ? -v : v);
    return true;
}

static bool on_box(int x, int y, int x0, int y0, int w, int h)
{
    return x >= x0 && x < x0 + w && y >= y0 && y < y0 + h;
}

bool seedqr_show_button_at(int x, int y)
{
    return on_box(x, y, SEEDQR_SHOW_X, SEEDQR_SHOW_Y, SEEDQR_SHOW_W, SEEDQR_SHOW_H);
}

bool seedqr_scan_button_at(int x, int y)
{
    return on_box(x, y, SEEDQR_SCAN_X, SEEDQR_SCAN_Y, SEEDQR_SCAN_W, SEEDQR_SCAN_H);
}

static void rect(unsigned char *buf, int w, int h, int x0, int y0, int rw, int rh,
                 unsigned char r, unsigned char g, unsigned char b)
{
    int x, y;

    for (y = y0; y < y0 + rh; y++)
        for (x = x0; x < x0 + rw; x++)
            fb_put_bgr8(buf, w, h, x, y, r, g, b);
}

/* A grey box with its words, the font's own size, in white in the middle. */
static void small_button(unsigned char *buf, int w, int h, int x0, int y0, int bw, int bh,
                         const char *text)
{
    rect(buf, w, h, x0, y0, bw, bh, NEWWORLD_BUTTON_R, NEWWORLD_BUTTON_G, NEWWORLD_BUTTON_B);
    font_draw_bgr8(buf, w, h, x0 + (bw - font_text_width(text, 1)) / 2, y0 + (bh - FONT_H) / 2,
                   text, 1, 255, 255, 255);
}

void seedqr_show_button_draw_bgr8(unsigned char *buf, int w, int h)
{
    small_button(buf, w, h, SEEDQR_SHOW_X, SEEDQR_SHOW_Y, SEEDQR_SHOW_W, SEEDQR_SHOW_H,
                 "RIGHT QR");
}

void seedqr_scan_button_draw_bgr8(unsigned char *buf, int w, int h)
{
    small_button(buf, w, h, SEEDQR_SCAN_X, SEEDQR_SCAN_Y, SEEDQR_SCAN_W, SEEDQR_SCAN_H,
                 "RIGHT  SCAN QR");
}

void seedqr_draw_bgr8(unsigned char *buf, int w, int h, uint32_t seed)
{
    char payload[SEEDQR_PAYLOAD_SIZE], text[SEED_TEXT_SIZE];
    QrCode q;
    int scale, span, left, x, y;

    fb_fill_bgr8(buf, w * h, SETTINGS_BG_R, SETTINGS_BG_G, SETTINGS_BG_B);
    seedqr_payload(seed, payload);
    if (!qr_encode(payload, &q))
        return; /* cannot happen: a seed's text always fits */
    scale = (SEEDQR_TEXT_Y - SEEDQR_TOP_Y - 4) / (q.size + 2 * SEEDQR_QUIET);
    if (scale > SEEDQR_SCALE_MAX)
        scale = SEEDQR_SCALE_MAX;
    span = (q.size + 2 * SEEDQR_QUIET) * scale;
    left = (w - span) / 2;
    rect(buf, w, h, left, SEEDQR_TOP_Y, span, span, 255, 255, 255);
    for (y = 0; y < q.size; y++)
        for (x = 0; x < q.size; x++)
            if (qr_dark(&q, x, y))
                rect(buf, w, h, left + (x + SEEDQR_QUIET) * scale,
                     SEEDQR_TOP_Y + (y + SEEDQR_QUIET) * scale, scale, scale, 0, 0, 0);
    seed_to_text(seed, text);
    font_draw_bgr8(buf, w, h, (w - font_text_width(text, TEXT_SCALE)) / 2, SEEDQR_TEXT_Y, text,
                   TEXT_SCALE, SETTINGS_GOLD_R, SETTINGS_GOLD_G, SETTINGS_GOLD_B);
    font_draw_bgr8(buf, w, h, w - font_text_width("B  BACK", 1) - SEEDQR_BACK_RIGHT, SEEDQR_BACK_Y,
                   "B  BACK", 1, NEWWORLD_GREY,
                   NEWWORLD_GREY, NEWWORLD_GREY);
}
