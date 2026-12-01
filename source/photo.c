#include "photo.h"

#include <stdio.h>

#include "walk.h"

/* Photo mode's state, flying and boxes (photo.h, row 7-11). */

void photo_init(Photo *p)
{
    Camera none = { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };

    p->on = false;
    p->ask = false;
    p->quit = false;
    p->frozen = false;
    p->shoot = false;
    p->cam = none;
    p->msg = PHOTO_MSG_NONE;
    p->number = 0;
    p->msg_left = 0.0f;
}

void photo_enter(Photo *p, const Camera *at)
{
    photo_init(p);
    p->on = true;
    p->cam = *at;
}

void photo_leave(Photo *p)
{
    p->on = false;
    p->ask = false;
    p->quit = false;
    p->frozen = false;
    p->shoot = false;
}

float photo_time(const Photo *p, float dt)
{
    return p->on && p->frozen ? 0.0f : dt;
}

/* v kept within mid - PHOTO_REACH .. mid + PHOTO_REACH. */
static float within(float v, float mid)
{
    if (v < mid - PHOTO_REACH)
        return mid - PHOTO_REACH;
    if (v > mid + PHOTO_REACH)
        return mid + PHOTO_REACH;
    return v;
}

void photo_fly(Photo *p, float yaw_rate, float pitch_rate, int pad_x, int pad_y, int rise,
               float dt, const Camera *eye)
{
    float vx, vz;

    camera_turn(&p->cam, yaw_rate * dt, pitch_rate * dt);
    walk_velocity(pad_x, pad_y, p->cam.yaw, &vx, &vz); /* up to WALK_SPEED */
    p->cam.x = within(p->cam.x + vx * (PHOTO_SPEED / WALK_SPEED) * dt, eye->x);
    p->cam.z = within(p->cam.z + vz * (PHOTO_SPEED / WALK_SPEED) * dt, eye->z);
    p->cam.y = within(p->cam.y + (float)rise * PHOTO_SPEED * dt, eye->y);
}

int photo_button_at(int x, int y)
{
    int b, x0;

    if (y < PHOTO_BTN_Y || y >= PHOTO_BTN_Y + PHOTO_BTN_H)
        return -1;
    for (b = 0; b < PHOTO_BTNS; b++) {
        x0 = PHOTO_BTN_X0 + b * (PHOTO_BTN_W + PHOTO_BTN_GAP);
        if (x >= x0 && x < x0 + PHOTO_BTN_W)
            return b;
    }
    return -1;
}

void photo_press(Photo *p, int button)
{
    if (button == PHOTO_BTN_SHOOT)
        p->shoot = true;
    else if (button == PHOTO_BTN_FREEZE)
        p->frozen = !p->frozen;
    else if (button == PHOTO_BTN_EXIT)
        p->quit = true;
}

bool photo_tab_hit(int x, int y)
{
    return x >= PHOTO_TAB_X && x < PHOTO_TAB_X + PHOTO_TAB_W && y >= PHOTO_TAB_Y &&
           y < PHOTO_TAB_Y + PHOTO_TAB_H;
}

void photo_said(Photo *p, int msg, int number)
{
    p->msg = msg;
    p->number = number;
    p->msg_left = PHOTO_MSG_SECS;
}

void photo_tick(Photo *p, float dt)
{
    if (p->msg == PHOTO_MSG_NONE)
        return;
    p->msg_left -= dt;
    if (p->msg_left <= 0.0f)
        p->msg = PHOTO_MSG_NONE;
}

void photo_msg_text(const Photo *p, char *text)
{
    if (p->msg == PHOTO_MSG_SAVED)
        snprintf(text, PHOTO_TEXT, "SAVED %04d", p->number);
    else if (p->msg == PHOTO_MSG_FULL)
        snprintf(text, PHOTO_TEXT, "PHOTOS FULL");
    else if (p->msg == PHOTO_MSG_FAILED)
        snprintf(text, PHOTO_TEXT, "PHOTO FAILED");
    else
        text[0] = '\0';
}
