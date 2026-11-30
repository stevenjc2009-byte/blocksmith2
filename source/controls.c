#include "controls.h"

#include "sneak.h"
#include "sound.h"
#include "walk.h"

void read_walk(const Camera *cam, const Player *p, const World *w, float dt, bool *sneak,
               float *vx, float *vz)
{
    circlePosition pad = { 0, 0 };

    if (hidKeysDown() & KEY_DDOWN) /* row 5-11 */
        *sneak = !*sneak;
    hidCircleRead(&pad);
    walk_velocity(pad.dx, pad.dy, cam->yaw, vx, vz);
    sneak_walk(*sneak, p, w, dt, vx, vz);
}

void read_look(LookInput *in, u32 ignore)
{
    u32 held = hidKeysHeld() & ~ignore;
    circlePosition cs = { 0, 0 };

    hidCstickRead(&cs);
    in->up = (held & KEY_X) != 0;
    in->down = (held & KEY_B) != 0;
    in->left = (held & KEY_Y) != 0;
    in->right = (held & KEY_A) != 0;
    in->cx = cs.dx;
    in->cy = cs.dy;
}

void read_settings(Settings *s)
{
    u32 down = hidKeysDown();

    if (down & KEY_TOUCH) {
        touchPosition touch;

        hidTouchRead(&touch);
        settings_touch(s, touch.px, touch.py);
    }
    if (down & KEY_DUP)
        settings_move(s, -1);
    if (down & KEY_DDOWN)
        settings_move(s, 1);
    if (down & KEY_DLEFT)
        settings_step(s, -1);
    if (down & KEY_DRIGHT)
        settings_step(s, 1);
    if (down & KEY_A)
        settings_press(s);
    if (down & KEY_B)
        s->controls = false;
    sound_volume(settings_music_gain(s), settings_sound_gain(s));
}
