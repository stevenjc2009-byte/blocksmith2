#include <math.h>

#include "bag.h"
#include "block.h"
#include "font.h"
#include "framebuffer.h"
#include "maptouch.h"
#include "player.h"
#include "saveui.h"

/* The build mode's drawing over the map (maptouch.h, row 9-11). */

#define VIEW_W (MAP_COLS * MAP_PX)
#define VIEW_H (MAP_ROWS * MAP_PX)

/* One pixel, only inside the map's drawing area. */
static void dot(unsigned char *buf, int w, int h, int x, int y, int r, int g, int b)
{
    if (x >= MAP_VIEW_X && x < MAP_VIEW_X + VIEW_W && y >= MAP_VIEW_Y && y < MAP_VIEW_Y + VIEW_H)
        fb_put_bgr8(buf, w, h, x, y, (unsigned char)r, (unsigned char)g, (unsigned char)b);
}

static void button(unsigned char *buf, int w, int h, int x, int wd, const char *text, bool lit)
{
    if (lit)
        bag_rect_bgr8(buf, w, h, x, MAP_BTN_Y, wd, MAP_BTN_H, BAG_OPEN_R, BAG_OPEN_G, BAG_OPEN_B);
    else
        bag_rect_bgr8(buf, w, h, x, MAP_BTN_Y, wd, MAP_BTN_H, SAVEUI_R, SAVEUI_G, SAVEUI_B);
    font_draw_bgr8(buf, w, h, x + (wd - font_text_width(text, 1)) / 2,
                   MAP_BTN_Y + (MAP_BTN_H - FONT_H) / 2, text, 1, 255, 255, 255);
}

/* The reach circle round the player, in yellow. */
static void circle(unsigned char *buf, int w, int h, const MapTab *m)
{
    float cx = (float)MAP_VIEW_X + (m->x - floorf(m->x) + (float)(MAP_COLS / 2)) * MAP_PX;
    float cy = (float)MAP_VIEW_Y + (m->z - floorf(m->z) + (float)(MAP_ROWS / 2)) * MAP_PX;
    float r = m->reach * MAP_PX;
    int n = (int)(6.2832f * r * 1.5f) + 8, i;

    for (i = 0; i < n; i++) {
        float a = 6.2832f * (float)i / (float)n;

        dot(buf, w, h, (int)floorf(cx + r * cosf(a)), (int)floorf(cy + r * sinf(a)), 255, 220, 40);
    }
}

/* The cell under the stylus: a 4 by 4 frame round its 2 by 2 pixels, white
 * in reach, red out of it (the column's top by what the map knows). */
static void highlight(unsigned char *buf, int w, int h, const MapTab *m)
{
    int x0 = (int)floorf(m->x) - MAP_COLS / 2, z0 = (int)floorf(m->z) - MAP_ROWS / 2;
    int px = MAP_VIEW_X + (m->hover_x - x0) * MAP_PX - 1;
    int py = MAP_VIEW_Y + (m->hover_z - z0) * MAP_PX - 1;
    int top = 0, ht = 0, i, g = 255, b = 255;

    if (mapstore_column(&m->store, m->hover_x, m->hover_z, &top, &ht)) {
        float dx = (float)m->hover_x + 0.5f - m->x;
        float dy = (float)ht + 0.5f - (m->y + PLAYER_EYE);
        float dz = (float)m->hover_z + 0.5f - m->z;

        if (dx * dx + dy * dy + dz * dz > m->reach * m->reach)
            g = b = 40;
    }
    for (i = 0; i < 4; i++) {
        dot(buf, w, h, px + i, py, 255, g, b);
        dot(buf, w, h, px + i, py + 3, 255, g, b);
        dot(buf, w, h, px, py + i, 255, g, b);
        dot(buf, w, h, px + 3, py + i, 255, g, b);
    }
}

void maptouch_draw_bgr8(unsigned char *buf, int w, int h, const MapTab *m)
{
    if (m->build) {
        circle(buf, w, h, m);
        if (m->hover)
            highlight(buf, w, h, m);
    }
    button(buf, w, h, MAP_BUILD_X, MAP_BUILD_W, "BUILD", m->build);
    if (m->build)
        button(buf, w, h, MAP_BREAK_X, MAP_BREAK_W, "BREAK", m->brk);
    button(buf, w, h, MAP_WP_X, MAP_WP_W, "MARK", m->wp); /* UI-1 */
}
