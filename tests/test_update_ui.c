#include <string.h>

#include "font.h"
#include "framebuffer.h"
#include "newworld.h"
#include "settings.h"
#include "test.h"
#include "update.h"
#include "update_draw.h"
#include "worldlist.h"

/* Row 7-14: the update screen's states, keys, words, progress and drawing
 * (update.h, update_draw.h). Called by test_game_update(). */

#define BW 320
#define BH 240
#define TW 400 /* the top screen */

static const UpdVersion k_game = { 0, 1, 0 };

static Update at(UpdState s)
{
    Update u;

    upd_open(&u, &k_game);
    u.state = s;
    u.check.found = (UpdVersion){ 0, 2, 0 };
    return u;
}

static UpdState after(UpdResult r)
{
    Update u;
    UpdCheck c;

    memset(&c, 0, sizeof c);
    c.result = r;
    upd_open(&u, &k_game);
    upd_checked(&u, &c);
    return u.state;
}

static void states(void)
{
    Update u;
    UpdCheck c;

    upd_open(&u, &k_game);
    CHECK_EQ_INT(u.state, UPD_CHECKING);
    CHECK_EQ_INT(after(UPD_RESULT_NEWER), UPD_FOUND);
    CHECK_EQ_INT(after(UPD_RESULT_SAME), UPD_UP_TO_DATE);
    CHECK_EQ_INT(after(UPD_RESULT_NONE), UPD_NO_UPDATE);
    CHECK_EQ_INT(after(UPD_RESULT_NO_CIA), UPD_NO_UPDATE);
    CHECK_EQ_INT(after(UPD_RESULT_NO_NET), UPD_CHECK_FAILED);
    CHECK_EQ_INT(after(UPD_RESULT_HTTP), UPD_CHECK_FAILED);
    CHECK_EQ_INT(after(UPD_RESULT_BAD), UPD_CHECK_FAILED);

    memset(&c, 0, sizeof c);
    c.result = UPD_RESULT_SAME;
    u = at(UPD_FOUND); /* a check only lands while CHECKING */
    upd_checked(&u, &c);
    CHECK_EQ_INT(u.state, UPD_FOUND);
    u = at(UPD_INSTALLING);
    upd_checked(&u, &c);
    CHECK_EQ_INT(u.state, UPD_INSTALLING);

    u = at(UPD_INSTALLING);
    upd_progress(&u, 30, 60);
    CHECK_EQ_INT(u.done == 30 && u.total == 60, 1);
    upd_installed(&u, true);
    CHECK_EQ_INT(u.state, UPD_INSTALLED);
    upd_progress(&u, 1, 2); /* not INSTALLING any more */
    CHECK_EQ_INT(u.done == 30 && u.total == 60, 1);
    upd_installed(&u, false);
    CHECK_EQ_INT(u.state, UPD_INSTALLED);
    u = at(UPD_INSTALLING);
    upd_installed(&u, false);
    CHECK_EQ_INT(u.state, UPD_INSTALL_FAILED);
    u = at(UPD_FOUND); /* no install ended without one started */
    upd_installed(&u, true);
    CHECK_EQ_INT(u.state, UPD_FOUND);
}

static void keys(void)
{
    static const UpdKey k_keys[] = { UPD_KEY_NONE, UPD_KEY_A, UPD_KEY_B, UPD_KEY_START };
    int s, k, gate = 0;
    Update u;

    /* The confirm gate: only A on FOUND ever installs. */
    for (s = UPD_CHECKING; s <= UPD_INSTALLED; s++)
        for (k = 0; k < 4; k++) {
            UpdAction a;

            u = at((UpdState)s);
            a = upd_key(&u, k_keys[k]);
            if ((a == UPD_ACT_INSTALL) != (s == UPD_FOUND && k_keys[k] == UPD_KEY_A))
                gate++;
            if ((u.state == UPD_INSTALLING && s != UPD_INSTALLING) != (a == UPD_ACT_INSTALL))
                gate++;
        }
    CHECK_EQ_INT(gate, 0);

    u = at(UPD_FOUND);
    u.done = 9;
    u.total = 9;
    CHECK_EQ_INT(upd_key(&u, UPD_KEY_A), UPD_ACT_INSTALL);
    CHECK_EQ_INT(u.state, UPD_INSTALLING);
    CHECK_EQ_INT(u.done == 0 && u.total == 0, 1); /* from nothing */
    CHECK_EQ_INT(upd_key(&u, UPD_KEY_A), UPD_ACT_NONE); /* not twice */
    CHECK_EQ_INT(upd_key(&u, UPD_KEY_B), UPD_ACT_NONE); /* no leaving mid-install */
    CHECK_EQ_INT(upd_key(&u, UPD_KEY_START), UPD_ACT_NONE);
    CHECK_EQ_INT(u.state, UPD_INSTALLING);

    u = at(UPD_FOUND);
    CHECK_EQ_INT(upd_key(&u, UPD_KEY_B), UPD_ACT_CLOSE); /* NOT NOW */
    CHECK_EQ_INT(upd_key(&u, UPD_KEY_NONE), UPD_ACT_NONE);
    u = at(UPD_CHECKING);
    CHECK_EQ_INT(upd_key(&u, UPD_KEY_B), UPD_ACT_NONE); /* waits for the reply */
    CHECK_EQ_INT(upd_key(&u, UPD_KEY_START), UPD_ACT_QUIT);
    u = at(UPD_UP_TO_DATE);
    CHECK_EQ_INT(upd_key(&u, UPD_KEY_B), UPD_ACT_CLOSE);
    u = at(UPD_NO_UPDATE);
    CHECK_EQ_INT(upd_key(&u, UPD_KEY_B), UPD_ACT_CLOSE);
    u = at(UPD_CHECK_FAILED);
    CHECK_EQ_INT(upd_key(&u, UPD_KEY_B), UPD_ACT_CLOSE);
    u = at(UPD_INSTALL_FAILED);
    CHECK_EQ_INT(upd_key(&u, UPD_KEY_B), UPD_ACT_CLOSE);
    u = at(UPD_INSTALLED); /* stale code: only quitting is left */
    CHECK_EQ_INT(upd_key(&u, UPD_KEY_B), UPD_ACT_NONE);
    CHECK_EQ_INT(upd_key(&u, UPD_KEY_A), UPD_ACT_NONE);
    CHECK_EQ_INT(upd_key(&u, UPD_KEY_START), UPD_ACT_QUIT);
}

static void progress(void)
{
    CHECK_EQ_INT(upd_percent(0, 0), 0);
    CHECK_EQ_INT(upd_percent(5, 0), 0); /* size not known */
    CHECK_EQ_INT(upd_percent(0, 100), 0);
    CHECK_EQ_INT(upd_percent(45, 100), 45);
    CHECK_EQ_INT(upd_percent(1, 3), 33);
    CHECK_EQ_INT(upd_percent(100, 100), 100);
    CHECK_EQ_INT(upd_percent(150, 100), 100); /* held to 100 */
    CHECK_EQ_INT(upd_percent(UINT32_MAX, UINT32_MAX), 100);
    CHECK_EQ_INT(upd_percent(2000000000u, 4000000000u), 50); /* no overflow */
    CHECK_EQ_INT(upd_percent(4000000000u, 4000000001u), 99);
    CHECK_EQ_INT(upd_bar_fill(50, 100, 280), 140);
    CHECK_EQ_INT(upd_bar_fill(200, 100, 280), 280);
    CHECK_EQ_INT(upd_bar_fill(0, 100, 280), 0);
    CHECK_EQ_INT(upd_bar_fill(50, 100, 0), 0);
    CHECK_EQ_INT(upd_bar_fill(50, 100, -5), 0);
}

static int line_is(const Update *u, const char *want)
{
    char text[64];

    upd_line(u, text, sizeof text);
    if (strcmp(text, want) == 0)
        return 1;
    printf("  line \"%s\", expected \"%s\"\n", text, want);
    return 0;
}

static int detail_is(const Update *u, const char *want)
{
    char text[64];

    upd_detail(u, text, sizeof text);
    if (strcmp(text, want) == 0)
        return 1;
    printf("  detail \"%s\", expected \"%s\"\n", text, want);
    return 0;
}

static int same(const char *a, const char *b)
{
    return a == NULL ? b == NULL : b != NULL && strcmp(a, b) == 0;
}

static void words(void)
{
    Update u = at(UPD_CHECKING);

    CHECK_EQ_INT(line_is(&u, "CHECKING..."), 1);
    CHECK_EQ_INT(detail_is(&u, "THIS IS V0.1.0"), 1);
    CHECK_EQ_INT(upd_left_button(&u) == NULL && upd_right_button(&u) == NULL, 1);
    u = at(UPD_UP_TO_DATE);
    CHECK_EQ_INT(line_is(&u, "UP TO DATE V0.1.0"), 1);
    CHECK_EQ_INT(same(upd_right_button(&u), "B  BACK") && !upd_left_button(&u), 1);
    u = at(UPD_FOUND);
    CHECK_EQ_INT(line_is(&u, "UPDATE V0.2.0 FOUND"), 1);
    CHECK_EQ_INT(detail_is(&u, "THIS IS V0.1.0"), 1);
    CHECK_EQ_INT(same(upd_left_button(&u), "A  INSTALL"), 1);
    CHECK_EQ_INT(same(upd_right_button(&u), "B  NOT NOW"), 1);
    u = at(UPD_NO_UPDATE);
    u.check.result = UPD_RESULT_NONE;
    CHECK_EQ_INT(line_is(&u, "NO UPDATE FOUND") && detail_is(&u, "NO RELEASES YET"), 1);
    u.check.result = UPD_RESULT_NO_CIA;
    CHECK_EQ_INT(detail_is(&u, "V0.2.0 HAS NO CIA FILE"), 1);
    u = at(UPD_CHECK_FAILED);
    u.check.result = UPD_RESULT_NO_NET;
    CHECK_EQ_INT(line_is(&u, "CHECK FAILED") && detail_is(&u, "NO CONNECTION"), 1);
    u.check.result = UPD_RESULT_HTTP;
    u.check.status = 500;
    CHECK_EQ_INT(detail_is(&u, "SERVER SAID 500"), 1);
    u.check.result = UPD_RESULT_BAD;
    CHECK_EQ_INT(detail_is(&u, "BAD REPLY"), 1);
    CHECK_EQ_INT(same(upd_right_button(&u), "B  BACK"), 1);
    u = at(UPD_INSTALLING);
    upd_progress(&u, 45, 100);
    CHECK_EQ_INT(line_is(&u, "INSTALLING 45%") && detail_is(&u, "KEEP THE 3DS ON"), 1);
    upd_progress(&u, 300, 100);
    CHECK_EQ_INT(line_is(&u, "INSTALLING 100%"), 1);
    CHECK_EQ_INT(upd_left_button(&u) == NULL && upd_right_button(&u) == NULL, 1);
    u = at(UPD_INSTALL_FAILED);
    CHECK_EQ_INT(line_is(&u, "INSTALL FAILED") && detail_is(&u, "THE GAME IS AS IT WAS"), 1);
    u = at(UPD_INSTALLED);
    CHECK_EQ_INT(line_is(&u, "INSTALLED") && detail_is(&u, "RESTART THE GAME"), 1);
    CHECK_EQ_INT(same(upd_left_button(&u), "START  QUIT") && !upd_right_button(&u), 1);
    u.can_restart = true; /* the .cia: START restarts into the new version */
    CHECK_EQ_INT(line_is(&u, "INSTALLED") && detail_is(&u, "START OPENS THE NEW ONE"), 1);
    CHECK_EQ_INT(same(upd_left_button(&u), "START  OPEN") && !upd_right_button(&u), 1);
    CHECK_EQ_INT(font_text_width(upd_left_button(&u), 2) <= WORLDLIST_BUTTON_W, 1); /* fits */
    CHECK_EQ_INT(upd_key(&u, UPD_KEY_START), UPD_ACT_QUIT);
    u = at(UPD_FOUND);
    u.can_restart = true; /* only INSTALLED says RESTART */
    CHECK_EQ_INT(same(upd_left_button(&u), "A  INSTALL"), 1);
}

static void buttons(void)
{
    int lx = WORLDLIST_LEFT_X + 5, rx = WORLDLIST_RIGHT_X + 5, y = WORLDLIST_TOP_Y + 5;
    Update u = at(UPD_FOUND);

    CHECK_EQ_INT(upd_button_at(&u, lx, y), UPD_KEY_A);
    CHECK_EQ_INT(upd_button_at(&u, rx, y), UPD_KEY_B);
    CHECK_EQ_INT(upd_button_at(&u, lx, WORLDLIST_TOP_Y - 1), UPD_KEY_NONE);
    CHECK_EQ_INT(upd_button_at(&u, -1, -1), UPD_KEY_NONE);
    u = at(UPD_CHECKING);
    CHECK_EQ_INT(upd_button_at(&u, lx, y) || upd_button_at(&u, rx, y), UPD_KEY_NONE);
    u = at(UPD_UP_TO_DATE);
    CHECK_EQ_INT(upd_button_at(&u, lx, y), UPD_KEY_NONE); /* no install by touch */
    CHECK_EQ_INT(upd_button_at(&u, rx, y), UPD_KEY_B);
    u = at(UPD_INSTALLING);
    CHECK_EQ_INT(upd_button_at(&u, lx, y) || upd_button_at(&u, rx, y), UPD_KEY_NONE);
    u = at(UPD_INSTALLED);
    CHECK_EQ_INT(upd_button_at(&u, lx, y), UPD_KEY_START);
    CHECK_EQ_INT(upd_button_at(&u, rx, y), UPD_KEY_NONE);
}

/* The pixel seen at (x, y) as 0xRRGGBB (framebuffer.h's layout). */
static int pixel(const unsigned char *buf, int w, int h, int x, int y)
{
    const unsigned char *p = buf + ((size_t)x * h + (size_t)(h - 1 - y)) * 3;

    (void)w;
    return p[2] << 16 | p[1] << 8 | p[0];
}

#define RGB(r, g, b) ((r) << 16 | (g) << 8 | (b))
#define BLUE RGB(NEWWORLD_PLAY_R, NEWWORLD_PLAY_G, NEWWORLD_PLAY_B)
#define BG RGB(SETTINGS_BG_R, SETTINGS_BG_G, SETTINGS_BG_B)

static void drawing(void)
{
    static unsigned char buf[TW * BH * 3];
    Update u = at(UPD_INSTALLING);
    int i, lit = 0, y0 = UPD_BAR_Y + UPD_BAR_H / 2;

    upd_progress(&u, 25, 100);
    upd_draw_bgr8(buf, BW, BH, &u);
    CHECK_EQ_INT(pixel(buf, BW, BH, UPD_BAR_X + 2, y0), BLUE); /* filled from the left */
    CHECK_EQ_INT(pixel(buf, BW, BH, UPD_BAR_X + UPD_BAR_W / 4 - 1, y0), BLUE);
    CHECK_EQ_INT(pixel(buf, BW, BH, UPD_BAR_X + UPD_BAR_W / 4 + 1, y0),
                 RGB(UPD_BAR_R, UPD_BAR_G, UPD_BAR_B));
    CHECK_EQ_INT(pixel(buf, BW, BH, WORLDLIST_LEFT_X + 2, WORLDLIST_TOP_Y + 2), BG); /* none */
    upd_progress(&u, 900, 100); /* past the end: held full, not past it */
    upd_draw_bgr8(buf, BW, BH, &u);
    CHECK_EQ_INT(pixel(buf, BW, BH, UPD_BAR_X + UPD_BAR_W - 1, y0), BLUE);
    CHECK_EQ_INT(pixel(buf, BW, BH, UPD_BAR_X + UPD_BAR_W, y0), BG);

    u = at(UPD_FOUND);
    upd_draw_bgr8(buf, BW, BH, &u);
    CHECK_EQ_INT(pixel(buf, BW, BH, WORLDLIST_LEFT_X + 2, WORLDLIST_TOP_Y + 2), BLUE);
    CHECK_EQ_INT(pixel(buf, BW, BH, WORLDLIST_RIGHT_X + 2, WORLDLIST_TOP_Y + 2),
                 RGB(NEWWORLD_BUTTON_R, NEWWORLD_BUTTON_G, NEWWORLD_BUTTON_B));
    CHECK_EQ_INT(pixel(buf, BW, BH, UPD_BAR_X + 2, y0), BG); /* no bar */
    for (i = 0; i < BW; i++) /* the line, in gold */
        lit += pixel(buf, BW, BH, i, UPD_LINE_Y) ==
               RGB(SETTINGS_GOLD_R, SETTINGS_GOLD_G, SETTINGS_GOLD_B);
    CHECK_EQ_INT(lit > 0, 1);

    /* '.' and '%', which the font lacks, are drawn: a dot's two rows. */
    fb_fill_bgr8(buf, BW * BH, 0, 0, 0);
    upd_text_draw_bgr8(buf, BW, BH, 10, 10, "1.%", 2, 255, 255, 255);
    CHECK_EQ_INT(pixel(buf, BW, BH, 10 + 12 + 2 * 2, 10 + 5 * 2), 0xFFFFFF);
    CHECK_EQ_INT(pixel(buf, BW, BH, 10 + 12 + 2 * 2, 10 + 4 * 2), 0);
    CHECK_EQ_INT(pixel(buf, BW, BH, 10 + 24, 10), 0xFFFFFF); /* '%' top left */
    CHECK_EQ_INT(pixel(buf, BW, BH, 10 + 2 * 2, 10 + 2), 0xFFFFFF); /* '1' through the font */

    /* The title screen's hint: on the top screen, clear of the version. */
    fb_fill_bgr8(buf, TW * BH, 0, 0, 0);
    upd_hint_draw_bgr8(buf, TW, BH);
    lit = 0;
    for (i = 0; i < TW; i++)
        lit += pixel(buf, TW, BH, i, UPD_HINT_Y) == 0xFFFFFF;
    CHECK_EQ_INT(lit > 20, 1);
    CHECK_EQ_INT(TW - UPD_HINT_INSET - font_text_width(UPD_HINT, 2) >
                     UPD_HINT_INSET + font_text_width("V9.99.99", 2) + 8,
                 1);
    CHECK_EQ_INT(UPD_HINT_Y + FONT_H * 2 < BH, 1);
}

void test_game_update_ui(void)
{
    states();
    keys();
    progress();
    words();
    buttons();
    drawing();
}
