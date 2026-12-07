#include "controls.h"

#include "font.h"
#include "keymap.h"
#include "n3ds.h"
#include "sneak.h"
#include "sound.h"
#include "sprint.h"
#include "texpack_glue.h"
#include "walk.h"

/* keymap.h's own copy of the key bits must be libctru's. */
_Static_assert(KEYMAP_BIT_A == KEY_A && KEYMAP_BIT_B == KEY_B && KEYMAP_BIT_X == KEY_X &&
                   KEYMAP_BIT_Y == KEY_Y && KEYMAP_BIT_L == KEY_L && KEYMAP_BIT_R == KEY_R,
               "keymap.h's face and shoulder bits");
_Static_assert(KEYMAP_BIT_DUP == KEY_DUP && KEYMAP_BIT_DDOWN == KEY_DDOWN &&
                   KEYMAP_BIT_DLEFT == KEY_DLEFT && KEYMAP_BIT_DRIGHT == KEY_DRIGHT,
               "keymap.h's D-pad bits");
_Static_assert(KEYMAP_BIT_ZL == KEY_ZL && KEYMAP_BIT_ZR == KEY_ZR, "keymap.h's ZL and ZR bits");

static const KeyMap *s_map; /* the buttons the game reads through (row 7-03) */

void controls_use(const KeyMap *m)
{
    s_map = m;
}

u32 keys_down(void)
{
    return s_map != NULL ? keymap_apply(s_map, hidKeysDown()) : hidKeysDown();
}

u32 keys_held(void)
{
    return s_map != NULL ? keymap_apply(s_map, hidKeysHeld()) : hidKeysHeld();
}

void read_walk(const Camera *cam, const Player *p, const World *w, float dt, bool *sneak,
               float *vx, float *vz)
{
    circlePosition pad = { 0, 0 };

    if (keys_down() & KEY_DDOWN) /* row 5-11 */
        *sneak = !*sneak;
    hidCircleRead(&pad);
    walk_velocity(pad.dx, pad.dy, cam->yaw, vx, vz);
    sneak_walk(*sneak, p, w, dt, vx, vz);
}

bool read_sprint(Survival *sv, const GameRules *r, bool can, float dt, float *vx, float *vz)
{
    static Sprint s_sprint;
    circlePosition pad = { 0, 0 };
    float fwd;

    hidCircleRead(&pad);
    fwd = (float)pad.dy / (float)WALK_PAD_FULL;
    if (fwd > 1.0f)
        fwd = 1.0f;
    return sprint_apply(&s_sprint, sv, r, fwd, can, dt, vx, vz);
}

void read_look(LookInput *in, u32 ignore)
{
    u32 held = keys_held() & ~ignore;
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
    if (s->controls || s->stats_page || s->pack_page || s->outfit_page || s->more_page) { /* a page up */
        settings_key(s, down);
        texpack_glue_poll(s); /* rows 7-12, 7-09: a pack used, or a new look */
        return;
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
    if (down & KEY_Y) /* row 7-11 */
        settings_photo(s);
    if (down & KEY_R) /* v0.4.0: MORE SETTINGS */
        settings_more_open(s);
    settings_live(s);
}

void settings_live(Settings *s)
{
    static bool started;

    if (!started) { /* row 7-13: is it a New 3DS? asked once */
        n3ds_start();
        started = true;
    }
    sound_volume(settings_music_gain(s), settings_sound_gain(s));
    font_set_big(s->big_text); /* FEAT-2 */
    settings_hardware(s); /* NEW 3DS SPEED, told to the system when it changes */
}
