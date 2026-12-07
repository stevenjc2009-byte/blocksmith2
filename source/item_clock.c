#include "item_clock.h"

#include <math.h>
#include <stdio.h>

#include "font.h"
#include "framebuffer.h"
#include "item.h"

/* ITM-3: the clock (item_clock.h). */

#define PI_F 3.14159265f

int clock_minute(float daytime)
{
    float f = daytime - floorf(daytime);

    return ((int)(f * 1440.0f) + 360) % 1440;
}

void clock_text(float daytime, char out[CLOCK_TEXT_LEN])
{
    int m = clock_minute(daytime);

    snprintf(out, CLOCK_TEXT_LEN, "%02d:%02d", m / 60, m % 60);
}

void clock_hands(int minute, int *hx, int *hy, int *mx, int *my)
{
    float ah = 2.0f * PI_F * (float)(minute % 720) / 720.0f, am = 2.0f * PI_F * (float)(minute % 60) / 60.0f;

    *hx = (int)lroundf(sinf(ah) * (float)CLOCK_HOUR);
    *hy = (int)lroundf(-cosf(ah) * (float)CLOCK_HOUR);
    *mx = (int)lroundf(sinf(am) * (float)CLOCK_MIN);
    *my = (int)lroundf(-cosf(am) * (float)CLOCK_MIN);
}

bool clock_held(const Hotbar *hb)
{
    return hotbar_block(hb) == ITEM_CLOCK;
}

static void ring(unsigned char *buf, int w, int h)
{
    int u, v, inner = (CLOCK_R - 2) * (CLOCK_R - 2), outer = CLOCK_R * CLOCK_R;

    for (v = -CLOCK_R; v <= CLOCK_R; v++)
        for (u = -CLOCK_R; u <= CLOCK_R; u++) {
            int d2 = u * u + v * v;

            if (d2 >= inner && d2 <= outer)
                fb_put_bgr8(buf, w, h, CLOCK_CX + u, CLOCK_CY + v, 220, 160, 20); /* gold */
            else if (d2 < inner)
                fb_put_bgr8(buf, w, h, CLOCK_CX + u, CLOCK_CY + v, 240, 232, 200);
        }
}

static void hand(unsigned char *buf, int w, int h, int dx, int dy, int len, int r, int g, int b)
{
    int i, u, v;

    for (i = 0; i <= len; i++)
        for (v = 0; v < 3; v++) /* a 3 by 3 blob, as the compass's needle */
            for (u = 0; u < 3; u++)
                fb_put_bgr8(buf, w, h, CLOCK_CX + dx * i / len + u - 1, CLOCK_CY + dy * i / len + v - 1,
                            (unsigned char)r, (unsigned char)g, (unsigned char)b);
}

void clock_draw_bgr8(unsigned char *buf, int w, int h, float daytime)
{
    char text[CLOCK_TEXT_LEN];
    int hx, hy, mx, my;

    clock_text(daytime, text);
    ring(buf, w, h);
    clock_hands(clock_minute(daytime), &hx, &hy, &mx, &my);
    hand(buf, w, h, hx, hy, CLOCK_HOUR, 40, 40, 40);
    hand(buf, w, h, mx, my, CLOCK_MIN, 200, 30, 30);
    font_draw_bgr8(buf, w, h, CLOCK_CX - font_text_width(text, 2) / 2, CLOCK_TEXT_Y, text, 2, 255, 255, 255);
}
