#ifndef PHOTO_H_INCLUDED
#define PHOTO_H_INCLUDED

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "camera.h"
#include "keymap.h"

/* Row 7-11: photo mode. Y on the settings list, or a tap on its PHOTO
 * box (top right), starts it (settings.h); SELECT or EXIT ends it. While
 * it is up the top screen shows only the world: no crosshair, no held
 * block or hand, no achievement banner; the player stands still (but
 * falls) and a camera of its own flies about: the Circle Pad moves it by
 * where it faces, the look keys and C-stick turn it, the camera view's
 * button (D-pad Up out of the box) takes it up and sneak's (D-pad Down)
 * down, never more than PHOTO_REACH blocks from the player's eye on any
 * axis, so it stays where the world is drawn. Break's button (R) or the
 * PHOTO box takes a photo: the top screen as it is drawn, saved as a PNG
 * (photo_file.c); place's button (L) or FREEZE stops the time of day and
 * starts it again. The bottom screen shows how, the three boxes and what
 * the last photo did. A survival player dying ends it. Pure C, no 3DS
 * calls, so the PC tests run it; photo_play.c is the 3DS glue. */

#define PHOTO_DIR "sdmc:/3ds/blocksmith2/photos"
#define PHOTO_MAX 9999       /* photo_0001.png .. photo_9999.png */
#define PHOTO_SPEED 6.0f     /* blocks a second the camera flies at a full push */
#define PHOTO_REACH 24.0f    /* blocks from the player's eye it may go, each axis */
#define PHOTO_MSG_SECS 2.0f  /* how long "SAVED 0007" stays */
#define PHOTO_TEXT 16        /* photo_msg_text()'s room, its 0 included */

/* What the last photo did. */
enum { PHOTO_MSG_NONE, PHOTO_MSG_SAVED, PHOTO_MSG_FAILED, PHOTO_MSG_FULL };

/* The bottom screen's three boxes, left to right, and where they are
 * (touch-screen points, x 0..319, y 0..239). */
enum { PHOTO_BTN_SHOOT, PHOTO_BTN_FREEZE, PHOTO_BTN_EXIT, PHOTO_BTNS };
#define PHOTO_BTN_X0 8
#define PHOTO_BTN_W 96
#define PHOTO_BTN_GAP 8
#define PHOTO_BTN_Y 176
#define PHOTO_BTN_H 40

/* The settings list's PHOTO box: right of the title, left of x 288. */
#define PHOTO_TAB_X 220
#define PHOTO_TAB_Y 4
#define PHOTO_TAB_W 60
#define PHOTO_TAB_H 22

#define PHOTO_TITLE_Y 8   /* "PHOTO MODE", twice the font's size */
#define PHOTO_HINT_Y0 30  /* the first how-to line; one each PHOTO_HINT_H */
#define PHOTO_HINT_H 17
#define PHOTO_KEY_X 180   /* each line's button */
#define PHOTO_MSG_Y 152   /* what the last photo did */

typedef struct {
    bool on;     /* photo mode is up */
    bool ask;    /* asked for on the settings screen: starts next frame */
    bool quit;   /* EXIT tapped: ends next frame (the tap is not the game's) */
    bool frozen; /* the time of day stands still */
    bool shoot;  /* take a photo of this frame's picture */
    Camera cam;  /* the free camera */
    int msg;     /* PHOTO_MSG_NONE .. */
    int number;  /* the photo's number, with PHOTO_MSG_SAVED */
    float msg_left; /* seconds msg still shows */
} Photo;

/* Off, nothing asked, nothing said. */
void photo_init(Photo *p);

/* Start: the camera where at is (the view the player had), time going. */
void photo_enter(Photo *p, const Camera *at);

/* End: off, nothing asked, time going again. */
void photo_leave(Photo *p);

/* dt seconds, or none while photo mode is up with the time frozen. */
float photo_time(const Photo *p, float dt);

/* dt seconds of flying: turn by the rates (radians a second, look.h),
 * then move by the Circle Pad (pad_x, pad_y as walk_velocity() takes them)
 * by where the camera now faces, at up to PHOTO_SPEED, and up (rise 1) or
 * down (-1); then kept within PHOTO_REACH of eye's x, y and z. */
void photo_fly(Photo *p, float yaw_rate, float pitch_rate, int pad_x, int pad_y, int rise,
               float dt, const Camera *eye);

/* The box at (x, y), PHOTO_BTN_SHOOT .., or -1 for none. */
int photo_button_at(int x, int y);

/* A box pressed (or its button): SHOOT asks for a photo, FREEZE stops or
 * starts the time, EXIT asks to end. -1 does nothing. */
void photo_press(Photo *p, int button);

/* Is (x, y) the settings list's PHOTO box? */
bool photo_tab_hit(int x, int y);

/* Say msg (with number, for PHOTO_MSG_SAVED) for PHOTO_MSG_SECS. */
void photo_said(Photo *p, int msg, int number);

/* dt seconds pass for the message. */
void photo_tick(Photo *p, float dt);

/* The message in words, capital letters ("SAVED 0007", "PHOTO FAILED",
 * "PHOTOS FULL", "" for none), into text (PHOTO_TEXT). */
void photo_msg_text(const Photo *p, char *text);

/* Draw the bottom screen while photo mode is up (photo_draw.c): BGR8,
 * w x h seen (320 x 240), kept the way fb_put_bgr8() describes; the
 * buttons named as keys has them. */
void photo_draw_bgr8(unsigned char *buf, int w, int h, const Photo *p, const KeyMap *keys);

/* Draw the settings list's PHOTO box. */
void photo_tab_draw_bgr8(unsigned char *buf, int w, int h);

#endif
