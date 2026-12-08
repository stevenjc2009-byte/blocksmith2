#include "hud.h"

#include <math.h>
#include <stdio.h>

#include "font.h"
#include "framebuffer.h"
#include "xp.h"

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

/* b the bubble's rim, B its inside. */
static const char *const k_bubble[5] = {
    ".bbb.",
    "bBBBb",
    "bBBBb",
    "bBBBb",
    ".bbb.",
};

int hud_bubble_x(int k)
{
    return HUD_FOOD_X0 + (HUD_ICON - HUD_BUBBLE) / 2 - k * HUD_PITCH;
}

static void bubbles(unsigned char *buf, int w, int h, const Survival *s)
{
    int left = (int)ceilf(s->air * (float)HUD_BUBBLES / SURVIVAL_AIR_S - 0.001f);
    int k, c, r, u, v;

    if (s->air >= SURVIVAL_AIR_S || survival_dead(s))
        return;
    for (k = 0; k < left && k < HUD_BUBBLES; k++)
        for (r = 0; r < 5; r++)
            for (c = 0; c < 5; c++) {
                char p = k_bubble[r][c];

                if (p == '.')
                    continue;
                for (v = 0; v < 2; v++)
                    for (u = 0; u < 2; u++)
                        fb_put_bgr8(buf, w, h, hud_bubble_x(k) + 2 * c + u, HUD_BUBBLE_Y + 2 * r + v,
                                    p == 'b' ? 70 : 170, p == 'b' ? 150 : 215, 255);
            }
}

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
    bubbles(buf, w, h, s); /* PLAY-4 */
}

void hud_xp_draw_bgr8(unsigned char *buf, int w, int h, const Survival *s)
{
    char text[8];
    int x, y, tw, x1, lit, sc = font_hud(1); /* FEAT-2 */

    snprintf(text, sizeof text, "%d", s->xp_level);
    tw = font_text_width(text, sc);
    x1 = HUD_FOOD_X0 + HUD_ICON - tw - 4; /* the bar's right end, before the number */
    lit = HUD_HEART_X0 + (int)(xp_fill(s) * (float)(x1 - HUD_HEART_X0) + 0.5f);
    for (y = HUD_XP_Y; y < HUD_XP_Y + HUD_XP_H; y++)
        for (x = HUD_HEART_X0; x < x1; x++) {
            if (x < lit)
                fb_put_bgr8(buf, w, h, x, y, 120, 230, 60);
            else
                fb_put_bgr8(buf, w, h, x, y, 30, 60, 24);
        }
    font_draw_bgr8(buf, w, h, x1 + 4, HUD_XP_TEXT_Y, text, sc, 150, 255, 90);
}
