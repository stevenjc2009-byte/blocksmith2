#include "settings.h"

#include "block.h"
#include "font.h"
#include "framebuffer.h"
#include "skin.h"

/* Drawing the character page (row 7-09, settings.h): each part's row and
 * its choice, and the figure flat, front and back, from the same texels
 * the skin tiles get (skin_texel()), so what is shown is what is worn. */

#define TEXT_SCALE 2
#define BOX_GREY 84 /* the arrow boxes, as on the list */
#define NAME_GREY 200
#define HINT_GREY 150
#define ARROW_HALF 6
#define BAND_W (SETTINGS_OUTFIT_FIG_X - 4) /* the chosen row's band stops short of the figure */
#define SWATCH_W 32
#define SWATCH_H 12
#define FIG_TEXELS_H 32

static void rect(unsigned char *buf, int w, int h, int x0, int y0, int rw, int rh,
                 unsigned char r, unsigned char g, unsigned char b)
{
    int x, y;

    for (y = y0; y < y0 + rh; y++)
        for (x = x0; x < x0 + rw; x++)
            fb_put_bgr8(buf, w, h, x, y, r, g, b);
}

static void centred(unsigned char *buf, int w, int h, int x, int y, const char *text, int scale,
                    unsigned char r, unsigned char g, unsigned char b)
{
    font_draw_bgr8(buf, w, h, x - font_text_width(text, scale) / 2, y, text, scale, r, g, b);
}

/* An arrow box from x0 on the row whose top is y0, pointing left (-1) or right (1). */
static void arrow(unsigned char *buf, int w, int h, int x0, int y0, int dir)
{
    int mid = y0 + SETTINGS_OUTFIT_H / 2 - 1;
    int tip = x0 + SETTINGS_OUTFIT_ARROW_W / 2 + (dir < 0 ? -ARROW_HALF / 2 : ARROW_HALF / 2);
    int i;

    rect(buf, w, h, x0 + 2, y0 + 2, SETTINGS_OUTFIT_ARROW_W - 4, SETTINGS_OUTFIT_H - 4, BOX_GREY,
         BOX_GREY, BOX_GREY);
    for (i = 0; i <= ARROW_HALF; i++)
        rect(buf, w, h, tip - dir * i, mid - i, 1, 2 * i + 1, 255, 255, 255);
}

/* Row r: its name, its arrows, its choice (a swatch, or the style's name). */
static void row(unsigned char *buf, int w, int h, const Settings *s, int r)
{
    int y0 = SETTINGS_OUTFIT_Y0 + r * SETTINGS_OUTFIT_H;
    int mid = (SETTINGS_OUTFIT_LESS_X + SETTINGS_OUTFIT_ARROW_W + SETTINGS_OUTFIT_MORE_X) / 2;
    bool chosen = r == s->outfit_row;
    unsigned char nr = NAME_GREY, ng = NAME_GREY, nb = NAME_GREY, vr = 255, vg = 255, vb = 255;

    if (chosen) {
        rect(buf, w, h, 0, y0, BAND_W, SETTINGS_OUTFIT_H, SETTINGS_ROW_R, SETTINGS_ROW_G,
             SETTINGS_ROW_B);
        nr = vr = SETTINGS_GOLD_R;
        ng = vg = SETTINGS_GOLD_G;
        nb = vb = SETTINGS_GOLD_B;
    }
    font_draw_bgr8(buf, w, h, SETTINGS_LABEL_X, y0 + (SETTINGS_OUTFIT_H - FONT_H * TEXT_SCALE) / 2,
                   outfit_part_name(r), TEXT_SCALE, nr, ng, nb);
    arrow(buf, w, h, SETTINGS_OUTFIT_LESS_X, y0, -1);
    arrow(buf, w, h, SETTINGS_OUTFIT_MORE_X, y0, 1);
    if (r == OUTFIT_STYLE) {
        centred(buf, w, h, mid, y0 + (SETTINGS_OUTFIT_H - FONT_H) / 2,
                outfit_style_name(s->outfit[OUTFIT_STYLE]), 1, vr, vg, vb);
    } else { /* a frame (gold when chosen) round the colour */
        uint32_t c = outfit_colour(s->outfit, r);
        int sx = mid - SWATCH_W / 2, sy = y0 + (SETTINGS_OUTFIT_H - SWATCH_H) / 2;

        rect(buf, w, h, sx - 1, sy - 1, SWATCH_W + 2, SWATCH_H + 2, vr, vg, vb);
        rect(buf, w, h, sx, sy, SWATCH_W, SWATCH_H, (unsigned char)(c >> 16),
             (unsigned char)(c >> 8), (unsigned char)c);
    }
}

/* The figure, flat, seen from the front (back 0) or behind (1): each
 * box's face as skin_face() gives it, laid out 16 x 32 texels. */
static void figure(unsigned char *buf, int w, int h, const SkinLook *look, int back)
{
    static const signed char at[SKIN_PARTS][2] = { { 4, 0 }, { 4, 8 },  { 0, 8 },
                                                    { 12, 8 }, { 4, 20 }, { 8, 20 } };
    int face = back ? FACE_POS_Z : FACE_NEG_Z, part, x, y, r[4];
    int left = SETTINGS_OUTFIT_FIG_X + back * SETTINGS_OUTFIT_FIG_STEP, k = SETTINGS_OUTFIT_SCALE;

    for (part = 0; part < SKIN_PARTS; part++) {
        int tile = skin_face(part, face, r);

        for (y = r[1]; y < r[3]; y++)
            for (x = r[0]; x < r[2]; x++) {
                uint32_t c = skin_texel(look, tile, x, y);

                rect(buf, w, h, left + (at[part][0] + x - r[0]) * k,
                     SETTINGS_OUTFIT_FIG_Y + (at[part][1] + y - r[1]) * k, k, k,
                     (unsigned char)(c >> 24), (unsigned char)(c >> 16), (unsigned char)(c >> 8));
            }
    }
    centred(buf, w, h, left + 8 * k, SETTINGS_OUTFIT_FIG_Y + FIG_TEXELS_H * k + 4,
            back ? "BACK" : "FRONT", 1, HINT_GREY, HINT_GREY, HINT_GREY);
}

void settings_outfit_draw_bgr8(unsigned char *buf, int w, int h, const Settings *s)
{
    SkinLook look;
    int r;

    centred(buf, w, h, w / 2, SETTINGS_TITLE_Y, "CHARACTER", TEXT_SCALE, 255, 255, 255);
    for (r = 0; r < OUTFIT_PARTS; r++)
        row(buf, w, h, s, r);
    outfit_look(s->outfit, &look);
    figure(buf, w, h, &look, 0);
    figure(buf, w, h, &look, 1);
    centred(buf, w, h, w / 2, SETTINGS_HINT_Y, "A NEXT  B BACK", TEXT_SCALE, HINT_GREY, HINT_GREY,
            HINT_GREY);
}
