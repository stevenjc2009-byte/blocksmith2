#include <3ds.h>

#include "frame.h"
#include "title.h"
#include "update.h"
#include "update_draw.h"
#include "update_net.h"
#include "update_screen.h"

/* The update screen's loop (update_screen.h). */

/* The key pressed this scan (A, then B, then START), or the button
 * tapped. */
static UpdKey key(const Update *u, u32 down)
{
    touchPosition touch;

    if (down & KEY_A)
        return UPD_KEY_A;
    if (down & KEY_B)
        return UPD_KEY_B;
    if (down & KEY_START)
        return UPD_KEY_START;
    if (down & KEY_TOUCH) {
        hidTouchRead(&touch);
        return upd_button_at(u, touch.px, touch.py);
    }
    return UPD_KEY_NONE;
}

bool update_screen_run(FpsCounter *fps, u64 *paced, bool show_fps)
{
    Update u;
    UpdVersion game;
    UpdCheck c;
    bool quit = true; /* unless B goes back: the system closing the game too */

    upd_version_game(&game);
    upd_open(&u, &game);
    u.can_restart = !envIsHomebrew(); /* the .cia; a .3dsx just quits */
    if (!updnet_check_start(&game)) {
        upd_check_reply(&c, 0, NULL, 0, &game); /* no thread: CHECK FAILED */
        upd_checked(&u, &c);
    }
    while (aptMainLoop()) {
        UpdAction act;
        u16 fw = 0, fh = 0;
        u8 *fb;

        hidScanInput();
        if (u.state == UPD_CHECKING && updnet_check_done(&c))
            upd_checked(&u, &c);
        if (u.state == UPD_INSTALLING) {
            uint32_t done, total;
            bool ok;

            if (updnet_install_poll(&done, &total, &ok)) {
                upd_progress(&u, done, total);
                upd_installed(&u, ok);
            } else {
                upd_progress(&u, done, total);
            }
        }
        act = upd_key(&u, key(&u, hidKeysDown()));
        if (act == UPD_ACT_INSTALL && !updnet_install_start(u.check.url))
            upd_installed(&u, false); /* no thread: INSTALL FAILED */
        if (act == UPD_ACT_CLOSE) {
            quit = false;
            break;
        }
        if (act == UPD_ACT_QUIT) {
            if (u.state == UPD_INSTALLED && u.can_restart)
                aptSetChainloaderToSelf(); /* on exit the 3DS starts the new version */
            break;
        }

        fb = gfxGetFramebuffer(GFX_BOTTOM, GFX_LEFT, &fw, &fh);
        upd_draw_bgr8(fb, fh, fw, &u);
        if (show_fps)
            fps_draw_bgr8(fb, fh, fw, fps->shown);
        gfxFlushBuffers();
        title_top();
        frame_end(fps, paced);
    }
    updnet_stop(); /* a check still out: waited for; an install: cancelled */
    return quit;
}
