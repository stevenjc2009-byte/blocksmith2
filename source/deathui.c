#include "deathui.h"

#include "bag.h"
#include "compass.h"
#include "font.h"
#include "framebuffer.h"
#include "saveui.h"

/* A line of text centred across the screen. */
static void centred(unsigned char *buf, int w, int h, int y, const char *text, int scale)
{
    font_draw_bgr8(buf, w, h, (w - font_text_width(text, scale)) / 2, y, text, scale, 255, 255, 255);
}

bool deathui_hit(DeathRule d, int x, int y)
{
    return d != DEATH_ONE_CHANCE && x >= DEATHUI_BUTTON_X && x < DEATHUI_BUTTON_X + DEATHUI_BUTTON_W &&
           y >= DEATHUI_BUTTON_Y && y < DEATHUI_BUTTON_Y + DEATHUI_BUTTON_H;
}

void deathui_coords_bgr8(unsigned char *buf, int w, int h, int x, int y, int z)
{
    char text[COMPASS_TEXT_LEN];

    compass_text((float)x, (float)y, (float)z, text);
    centred(buf, w, h, DEATHUI_COORDS_Y, text, 2);
}

void deathui_draw_bgr8(unsigned char *buf, int w, int h, DeathRule d)
{
    fb_fill_bgr8(buf, w * h, DEATHUI_R, DEATHUI_G, DEATHUI_B);
    if (d == DEATH_ONE_CHANCE) {
        centred(buf, w, h, DEATHUI_TITLE_Y, "GAME OVER", 3);
        centred(buf, w, h, DEATHUI_NOTE_Y, "ONE CHANCE WORLD", 2);
        centred(buf, w, h, DEATHUI_BUTTON_Y + 14, "START SAVES AND QUITS", 1);
        return;
    }
    centred(buf, w, h, DEATHUI_TITLE_Y, "YOU DIED", 3);
    centred(buf, w, h, DEATHUI_NOTE_Y, d == DEATH_KEEP_ITEMS ? "ITEMS KEPT" : "ITEMS DROPPED", 2);
    bag_rect_bgr8(buf, w, h, DEATHUI_BUTTON_X, DEATHUI_BUTTON_Y, DEATHUI_BUTTON_W, DEATHUI_BUTTON_H,
                  SAVEUI_R, SAVEUI_G, SAVEUI_B);
    centred(buf, w, h, DEATHUI_BUTTON_Y + (DEATHUI_BUTTON_H - FONT_H * 2) / 2, "RESPAWN", 2);
}
