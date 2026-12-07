#include "armor.h"
#include "framebuffer.h"
#include "hud.h"

/* PLAY-1: the armor row over the hearts (hud.h). A little shield per two
 * defence points, a half one for an odd point, the empty ones not drawn. */

static const char *const k_shield[5] = {
    "XXXXX",
    "XXXXX",
    "XXXXX",
    ".XXX.",
    "..X..",
};

int hud_armor_x(int k)
{
    return HUD_HEART_X0 + k * HUD_ARMOR_PITCH;
}

void hud_armor_draw_bgr8(unsigned char *buf, int w, int h, int points)
{
    int k, c, r, u, v;

    for (k = 0; k < HUD_ARMOR_ICONS && points - 2 * k > 0; k++) {
        bool half = points - 2 * k == 1;

        for (r = 0; r < 5; r++)
            for (c = 0; c < 5; c++) {
                bool lit = !half || c < 3;

                if (k_shield[r][c] == '.')
                    continue;
                for (v = 0; v < 2; v++)
                    for (u = 0; u < 2; u++)
                        fb_put_bgr8(buf, w, h, hud_armor_x(k) + 2 * c + u, HUD_ARMOR_Y + 2 * r + v,
                                    lit ? (c == 0 || r == 0 ? 236 : 188) : HUD_EMPTY_GREY,
                                    lit ? (c == 0 || r == 0 ? 238 : 192) : HUD_EMPTY_GREY,
                                    lit ? (c == 0 || r == 0 ? 242 : 204) : HUD_EMPTY_GREY);
            }
    }
}
