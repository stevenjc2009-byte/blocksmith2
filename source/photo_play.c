#include "photo_play.h"

#include "camview.h"
#include "controls.h"
#include "look.h"
#include "photo_file.h"
#include "player.h"
#include "survival.h"
#include "survive_ride.h"

/* Photo mode in the game (photo_play.h), row 7-11. */

bool photo_step(const SurviveParts *sp, Settings *s, u32 *stale, float dt)
{
    Camera at = *sp->cam;
    bool was = s->photo.on;
    bool dead = sp->rules->mode == GAMEMODE_SURVIVAL && survival_dead(sp->survival);
    LookInput in;
    circlePosition pad = { 0, 0 };
    float yaw_rate, pitch_rate;
    u32 held, down;
    int rise;

    if (s->photo.ask)
        camview_place(sp->world, sp->cam, s->camera, &at); /* starts where the view is */
    if (!settings_photo_step(s, &at, dead))
        return false;
    if (!was)
        *stale |= keys_held(); /* Y, say, that asked for it: not a turn */
    held = keys_held() & ~*stale;
    down = keys_down();
    read_look(&in, *stale);
    in.dead = s->dead; /* FEAT-3 */
    look_rates(&in, settings_look_deg(s), s->invert, &yaw_rate, &pitch_rate);
    hidCircleRead(&pad);
    rise = ((held & KEY_DUP) != 0) - ((held & KEY_DDOWN) != 0); /* camera view, sneak */
    photo_fly(&s->photo, yaw_rate, pitch_rate, pad.dx, pad.dy, rise, dt, sp->cam);
    if (down & KEY_R) /* the break button */
        photo_press(&s->photo, PHOTO_BTN_SHOOT);
    if (down & KEY_L) /* the place button */
        photo_press(&s->photo, PHOTO_BTN_FREEZE);
    if (hidKeysDown() & KEY_TOUCH) {
        touchPosition touch;

        hidTouchRead(&touch);
        photo_press(&s->photo, photo_button_at(touch.px, touch.py));
    }
    photo_tick(&s->photo, dt);
    if (!survive_riding())
        player_step(sp->player, sp->world, 0.0f, 0.0f, dt); /* still, but falls */
    return true;
}

void photo_capture(Photo *p)
{
    u16 fw = 0, fh = 0;
    u8 *fb;
    int n = 0, said;

    if (!p->on || !p->shoot)
        return;
    p->shoot = false;
    /* The picture the GPU just copied out, sideways: fw is 240 (the
     * screen's height), fh 400. */
    fb = gfxGetFramebuffer(GFX_TOP, GFX_LEFT, &fw, &fh);
    GSPGPU_InvalidateDataCache(fb, (u32)fw * fh * 3);
    said = photo_save(PHOTO_DIR, PHOTO_MAX, fb, fh, fw, &n);
    photo_said(p, said, n);
}
