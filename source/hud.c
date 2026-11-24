#include "hud.h"

#include "framebuffer.h"

/* The pictures, 7 by 7: X a heart's red; M a food icon's meat, B its bone. */
static const char *const k_heart[7] = {
    ".XX.XX.",
    "XXXXXXX",
    "XXXXXXX",
    "XXXXXXX",
    ".XXXXX.",
    "..XXX..",
    "...X...",
};

static const char *const k_food[7] = {
    "....MM.",
    "...MMMM",
    "..MMMMM",
    "..MMMM.",
    ".BBM...",
    "BB.....",
    "B......",
};

int hud_heart_x(int k)
{
    return HUD_HEART_X0 + k * HUD_PITCH;
}

int hud_food_x(int k)
{
    return HUD_FOOD_X0 - k * HUD_PITCH;
}

/* One icon at (x0, HUD_Y): points 2 or more whole, 1 half (the left four
 * columns with left_half, for a heart; else the right four, for food), 0
 * or less empty. */
static void icon(unsigned char *buf, int w, int h, int x0, const char *const pic[7], int points,
                 bool left_half)
{
    int c, r, u, v;

    for (r = 0; r < 7; r++)
        for (c = 0; c < 7; c++) {
            char p = pic[r][c];
            bool lit = points >= 2 || (points == 1 && (left_half ? c < 4 : c >= 3));
            unsigned char cr = HUD_EMPTY_GREY, cg = HUD_EMPTY_GREY, cb = HUD_EMPTY_GREY;

            if (p == '.')
                continue;
            if (lit && p == 'X') {
                cr = 220;
                cg = 30;
                cb = 40;
            } else if (lit && p == 'M') {
                cr = 190;
                cg = 105;
                cb = 45;
            } else if (lit && p == 'B') {
                cr = 240;
                cg = 232;
                cb = 210;
            }
            for (v = 0; v < 2; v++)
                for (u = 0; u < 2; u++)
                    fb_put_bgr8(buf, w, h, x0 + 2 * c + u, HUD_Y + 2 * r + v, cr, cg, cb);
        }
}

void hud_draw_bgr8(unsigned char *buf, int w, int h, const Survival *s)
{
    int k;

    for (k = 0; k < HUD_ICONS; k++) {
        icon(buf, w, h, hud_heart_x(k), k_heart, s->health - 2 * k, true);
        icon(buf, w, h, hud_food_x(k), k_food, s->food - 2 * k, false);
    }
}
