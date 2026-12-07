#include <math.h>

#include "font.h"
#include "framebuffer.h"
#include "waypoint.h"

/* UI-1: waypoints over the open map (waypoint.h): ours a filled 5 by 5
 * square, others' an open one, each in its colour; in view with its name
 * beside it, out of view stuck to the nearest edge (as MECH-10's mark).
 * At most WP_OWN + WP_OTHER small squares and names a frame. */

#define VIEW_W (MAP_COLS * MAP_PX)
#define VIEW_H (MAP_ROWS * MAP_PX)

static int clamp(int v, int lo, int hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}

static void one(unsigned char *buf, int w, int h, const Waypoint *p, bool own, int x0, int z0)
{
    int cu = p->x - x0, cv = p->z - z0;
    bool in = cu >= 0 && cu < MAP_COLS && cv >= 0 && cv < MAP_ROWS;
    int cx = clamp(MAP_VIEW_X + cu * MAP_PX, MAP_VIEW_X + 2, MAP_VIEW_X + VIEW_W - 3);
    int cy = clamp(MAP_VIEW_Y + cv * MAP_PX, MAP_VIEW_Y + 2, MAP_VIEW_Y + VIEW_H - 3);
    int rgb = waypoint_rgb(p->color), r = rgb >> 16, g = (rgb >> 8) & 255, b = rgb & 255;
    int u, v, tw, tx, ty;

    for (v = -2; v <= 2; v++)
        for (u = -2; u <= 2; u++)
            if (own || u == -2 || u == 2 || v == -2 || v == 2)
                fb_put_bgr8(buf, w, h, cx + u, cy + v, (unsigned char)r, (unsigned char)g, (unsigned char)b);
    if (!in)
        return;
    tw = font_text_width(p->name, 1);
    tx = cx + 4 + tw <= MAP_VIEW_X + VIEW_W ? cx + 4 : cx - 4 - tw; /* left of it at the right edge */
    ty = clamp(cy - FONT_H / 2, MAP_VIEW_Y, MAP_VIEW_Y + VIEW_H - FONT_H);
    font_draw_bgr8(buf, w, h, tx + 1, ty + 1, p->name, 1, 0, 0, 0); /* shadowed */
    font_draw_bgr8(buf, w, h, tx, ty, p->name, 1, r, g, b);
}

void waypoints_draw_bgr8(unsigned char *buf, int w, int h, const MapTab *m, const Waypoints *wp)
{
    int x0 = (int)floorf(m->x) - MAP_COLS / 2, z0 = (int)floorf(m->z) - MAP_ROWS / 2;
    int i;

    for (i = 0; i < WP_OTHER; i++)
        if (wp->other[i].live && wp->other[i].dim == wp->dim)
            one(buf, w, h, &wp->other[i], false, x0, z0);
    for (i = 0; i < WP_OWN; i++) /* ours over theirs */
        if (wp->own[i].live && wp->own[i].dim == wp->dim)
            one(buf, w, h, &wp->own[i], true, x0, z0);
}
