#include "compass.h"

#include <math.h>
#include <stdio.h>

#include "font.h"
#include "framebuffer.h"

#define PI_F 3.14159265f
#define TAIL 20 /* the needle's south end */

static const char *const s_names[8] = { "N", "NE", "E", "SE", "S", "SW", "W", "NW" };

int compass_floor(float v)
{
    return (int)floorf(v);
}

void compass_text(float x, float y, float z, char out[COMPASS_TEXT_LEN])
{
    snprintf(out, COMPASS_TEXT_LEN, "X %d  Y %d  Z %d", compass_floor(x), compass_floor(y),
             compass_floor(z));
}

int compass_facing(float yaw)
{
    int k = (int)floorf(yaw / (PI_F / 4.0f) + 0.5f);

    return ((k % 8) + 8) % 8;
}

const char *compass_facing_name(int facing)
{
    return s_names[facing & 7];
}

void compass_needle(float yaw, int len, int *dx, int *dy)
{
    *dx = (int)lroundf(-sinf(yaw) * (float)len); /* north turns the other way from the player */
    *dy = (int)lroundf(-cosf(yaw) * (float)len);
}

static void dot(unsigned char *buf, int w, int h, int x, int y, int r, int g, int b)
{
    int u, v;

    for (v = 0; v < 3; v++) /* a 3 by 3 blob: the line's thickness */
        for (u = 0; u < 3; u++)
            fb_put_bgr8(buf, w, h, x + u - 1, y + v - 1, (unsigned char)r, (unsigned char)g,
                        (unsigned char)b);
}

/* A line from the dial's middle to offset (dx, dy), by whole steps. */
static void spoke(unsigned char *buf, int w, int h, int dx, int dy, int len, int r, int g, int b)
{
    int i;

    for (i = 0; i <= len; i++)
        dot(buf, w, h, COMPASS_CX + dx * i / len, COMPASS_CY + dy * i / len, r, g, b);
}

static void ring(unsigned char *buf, int w, int h)
{
    int u, v;
    int inner = (COMPASS_R - 2) * (COMPASS_R - 2), outer = COMPASS_R * COMPASS_R;

    for (v = -COMPASS_R; v <= COMPASS_R; v++)
        for (u = -COMPASS_R; u <= COMPASS_R; u++) {
            int d2 = u * u + v * v;

            if (d2 >= inner && d2 <= outer)
                fb_put_bgr8(buf, w, h, COMPASS_CX + u, COMPASS_CY + v, 20, 50, 20);
            else if (d2 < inner)
                fb_put_bgr8(buf, w, h, COMPASS_CX + u, COMPASS_CY + v, 95, 165, 75);
        }
}

void compass_draw_bgr8(unsigned char *buf, int w, int h, const MapTab *m)
{
    char text[COMPASS_TEXT_LEN];
    const char *face = compass_facing_name(compass_facing(m->yaw));
    int dx, dy;

    compass_text(m->x, m->y, m->z, text);
    font_draw_bgr8(buf, w, h, (w - font_text_width(text, 2)) / 2, COMPASS_COORD_Y, text, 2, 255,
                   255, 255);
    font_draw_bgr8(buf, w, h, COMPASS_FACE_X, COMPASS_FACE_Y, face, 3, 255, 255, 255);
    ring(buf, w, h);
    compass_needle(m->yaw, TAIL, &dx, &dy);
    spoke(buf, w, h, -dx, -dy, TAIL, 235, 235, 235); /* the south end, opposite */
    compass_needle(m->yaw, COMPASS_NEEDLE, &dx, &dy);
    spoke(buf, w, h, dx, dy, COMPASS_NEEDLE, 220, 30, 30); /* north: red, over the other */
}
