#include <3ds.h>
#include <string.h>

#include "frame.h"
#include "game_net.h"
#include "joinform.h"
#include "joinscreen.h"
#include "save.h"
#include "title.h"

/* The JOIN SERVER screen's loop (joinscreen.h). */

#define JOIN_PATH SAVE_ROOT "/join.dat"

static JoinForm s_form;
static char s_note[NP_REASON]; /* why a join failed, kept while shown */
static char s_left[NP_REASON]; /* why the last game on a server ended, till shown */

/* Y: the name tag on the 3DS keyboard. One scan afterwards, as start.c's
 * type_seed() does, so the keys that closed it press nothing here. */
static const char *type_name(void)
{
    SwkbdState kb;
    char text[NET_NAME_MAX * 4 + 1], name[NET_NAME_MAX + 1];
    const char *bad = NULL;

    swkbdInit(&kb, SWKBD_TYPE_NORMAL, 2, NET_NAME_MAX);
    swkbdSetHintText(&kb, "Your name tag");
    swkbdSetInitialText(&kb, s_form.name);
    swkbdSetValidation(&kb, SWKBD_NOTEMPTY_NOTBLANK, 0, 0);
    text[0] = '\0';
    if (swkbdInputText(&kb, text, sizeof text) == SWKBD_BUTTON_CONFIRM) {
        bad = joinform_name(text, name);
        if (!bad) {
            memcpy(s_form.name, name, sizeof s_form.name);
            joinform_write(&s_form, JOIN_PATH);
        }
    }
    hidScanInput();
    return bad;
}

/* X: the server code (an invite code, a.b.c.d:port or host.name:port). */
static const char *type_code(void)
{
    SwkbdState kb;
    char text[JOINFORM_TEXT * 4 + 1];
    const char *bad = NULL;
    HostAddr a;
    int i;

    swkbdInit(&kb, SWKBD_TYPE_NORMAL, 2, JOINFORM_TEXT - 1);
    swkbdSetHintText(&kb, "Code, IP:port or name:port");
    swkbdSetInitialText(&kb, s_form.code);
    swkbdSetValidation(&kb, SWKBD_NOTEMPTY_NOTBLANK, 0, 0);
    text[0] = '\0';
    if (swkbdInputText(&kb, text, sizeof text) == SWKBD_BUTTON_CONFIRM) {
        for (i = 0; text[i]; i++)
            if (text[i] >= 'a' && text[i] <= 'z')
                text[i] = (char)(text[i] - 'a' + 'A');
        bad = strlen(text) >= JOINFORM_TEXT ? "THAT CODE IS NOT RIGHT" : joinform_target(text, &a);
        if (!bad) {
            memcpy(s_form.code, text, strlen(text) + 1);
            joinform_write(&s_form, JOIN_PATH);
        }
    }
    hidScanInput();
    return bad;
}

static void stop(void)
{
    game_net_leave();
    game_net_free();
}

static void draw(FpsCounter *fps, u64 *paced, bool show_fps, const char *note, bool bad,
                 bool busy)
{
    u16 fw = 0, fh = 0;
    u8 *fb = gfxGetFramebuffer(GFX_BOTTOM, GFX_LEFT, &fw, &fh);

    joinform_draw_bgr8(fb, fh, fw, &s_form, note, bad, busy);
    if (show_fps)
        fps_draw_bgr8(fb, fh, fw, fps->shown);
    gfxFlushBuffers();
    title_top();
    frame_end(fps, paced);
}

JoinResult joinscreen_run(FpsCounter *fps, u64 *paced, bool show_fps,
                          const uint8_t outfit[NET_OUTFIT])
{
    const char *note = NULL;
    bool bad = false, busy = false;
    u64 last = osGetTime();

    if (!joinform_read(&s_form, JOIN_PATH, (uint32_t)svcGetSystemTick()))
        joinform_write(&s_form, JOIN_PATH); /* the fresh id, kept for good */
    while (aptMainLoop()) {
        u32 down;
        int tx = -1, ty = -1;
        JoinFormButton b;
        u64 now = osGetTime();
        float dt = (float)(now - last) / 1000.0f;

        last = now;
        if (dt > 0.1f)
            dt = 0.1f;
        hidScanInput();
        down = hidKeysDown();
        if (down & KEY_TOUCH) {
            touchPosition touch;

            hidTouchRead(&touch);
            tx = touch.px;
            ty = touch.py;
        }
        b = joinform_button_at(tx, ty, busy);
        if (down & KEY_START) {
            if (busy)
                stop();
            return JOIN_QUIT;
        }
        if (busy && ((down & KEY_B) || b == JOINFORM_BACK)) {
            stop();
            busy = false;
            note = NULL;
        } else if (busy) {
            int phase = game_net_wait(dt);

            if (phase == NP_PLAYING)
                return JOIN_PLAY;
            if (phase == NP_ENDED) {
                memcpy(s_note, game_net_reason(), sizeof s_note);
                s_note[sizeof s_note - 1] = 0;
                game_net_free();
                busy = false;
                note = s_note;
                bad = true;
            } else {
                note = phase == NP_CONNECTING ? "CONNECTING" : "JOINING";
            }
        } else if ((down & KEY_B) || b == JOINFORM_BACK) {
            return JOIN_BACK;
        } else if ((down & KEY_Y) || b == JOINFORM_NAME) {
            note = type_name();
            bad = note != NULL;
        } else if ((down & KEY_X) || b == JOINFORM_CODE) {
            note = type_code();
            bad = note != NULL;
        } else if ((down & KEY_A) || b == JOINFORM_JOIN) {
            const char *why = NULL;

            bad = true;
            if (!s_form.name[0])
                note = "TYPE A NAME TAG FIRST";
            else if (!s_form.code[0])
                note = "TYPE THE SERVER CODE";
            else if (!game_net_join(&s_form, outfit, &why))
                note = why;
            else {
                busy = true;
                bad = false;
                note = "CONNECTING";
            }
        }
        draw(fps, paced, show_fps, note, bad, busy);
    }
    if (busy)
        stop();
    return JOIN_QUIT;
}

void joinscreen_left(const char *why)
{
    int i;

    for (i = 0; why[i] && i < NP_REASON - 1; i++)
        s_left[i] = why[i];
    s_left[i] = 0;
}

bool joinscreen_show_left(FpsCounter *fps, u64 *paced, bool show_fps)
{
    while (s_left[0] && aptMainLoop()) {
        u16 fw = 0, fh = 0;
        u8 *fb;

        hidScanInput();
        if (hidKeysDown() & (KEY_A | KEY_B | KEY_TOUCH)) {
            s_left[0] = 0;
            hidScanInput();
            break;
        }
        fb = gfxGetFramebuffer(GFX_BOTTOM, GFX_LEFT, &fw, &fh);
        joinform_ended_draw_bgr8(fb, fh, fw, s_left);
        if (show_fps)
            fps_draw_bgr8(fb, fh, fw, fps->shown);
        gfxFlushBuffers();
        title_top();
        frame_end(fps, paced);
    }
    return aptMainLoop();
}
