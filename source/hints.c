#include "hints.h"

#include "font.h"
#include "framebuffer.h"
#include "settings.h"

/* FEAT-1: first-time hints (hints.h). */

#define SCALE 2

static const char *const LINES[HINT_COUNT][2] = {
    { "THE BAG HOLDS 27 MORE", "TAP ONE SLOT THEN ANOTHER" },
    { "PUT ITEMS IN THE GRID", "TAP WHAT IT MAKES TO CRAFT" },
    { "THIS BED IS YOUR SPAWN NOW", "L ON IT AT NIGHT TO SLEEP" },
    { "NIGHT BRINGS MONSTERS", "BUILD A SHELTER OR SLEEP" },
};

static Hints s_live = { HINTS_NONE, 0.0f, false, false };

void hints_init(Hints *h)
{
    h->showing = HINTS_NONE;
    h->left = 0.0f;
    h->started = false;
    h->had_bed = false;
}

Hints *hints_live(void)
{
    return &s_live;
}

const char *hints_line(int id, int line)
{
    if (id < 0 || id >= HINT_COUNT || line < 0 || line > 1)
        return "";
    return LINES[id][line];
}

bool hints_step(Hints *h, uint8_t *seen, const HintsFrame *f, float dt)
{
    bool due[HINT_COUNT];
    bool got_bed = h->started && f->bed && !h->had_bed;
    int i;

    h->had_bed = f->bed;
    h->started = true;
    if (h->showing != HINTS_NONE) {
        h->left -= dt;
        if (h->left > 0.0f)
            return false;
        h->showing = HINTS_NONE;
    }
    if (!f->survival)
        return false;
    due[HINT_BAG] = f->bag;
    due[HINT_CRAFT] = f->craft;
    due[HINT_BED] = got_bed;
    due[HINT_NIGHT] = f->night;
    for (i = 0; i < HINT_COUNT; i++)
        if (due[i] && !(*seen & (1u << i))) {
            *seen = (uint8_t)(*seen | (1u << i));
            h->showing = i;
            h->left = HINTS_SHOW_S;
            return true;
        }
    return false;
}

static void rect(unsigned char *buf, int w, int h, int x0, int y0, int rw, int rh, unsigned char r,
                 unsigned char g, unsigned char b)
{
    int x, y;

    for (y = y0; y < y0 + rh; y++)
        for (x = x0; x < x0 + rw; x++)
            fb_put_bgr8(buf, w, h, x, y, r, g, b);
}

void hints_draw_bgr8(unsigned char *buf, int w, int h, const Hints *h_)
{
    const char *a, *b;
    int tw, bw, bh, x0, line = FONT_H * SCALE;

    if (h_->showing == HINTS_NONE)
        return;
    a = hints_line(h_->showing, 0);
    b = hints_line(h_->showing, 1);
    tw = font_text_width(a, SCALE);
    if (font_text_width(b, SCALE) > tw)
        tw = font_text_width(b, SCALE);
    bw = tw + 2 * HINTS_PAD;
    bh = 2 * line + HINTS_GAP + 2 * HINTS_PAD;
    x0 = (w - bw) / 2;
    rect(buf, w, h, x0, HINTS_Y, bw, bh, 255, 255, 255); /* a white edge round it */
    rect(buf, w, h, x0 + 1, HINTS_Y + 1, bw - 2, bh - 2, SETTINGS_BG_R, SETTINGS_BG_G, SETTINGS_BG_B);
    font_draw_bgr8(buf, w, h, (w - font_text_width(a, SCALE)) / 2, HINTS_Y + HINTS_PAD, a, SCALE,
                   SETTINGS_GOLD_R, SETTINGS_GOLD_G, SETTINGS_GOLD_B);
    font_draw_bgr8(buf, w, h, (w - font_text_width(b, SCALE)) / 2, HINTS_Y + HINTS_PAD + line + HINTS_GAP,
                   b, SCALE, 255, 255, 255);
}
