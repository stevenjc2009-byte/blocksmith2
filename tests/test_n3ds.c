#include <string.h>

#include "font.h"
#include "hotbar.h"
#include "keymap.h"
#include "n3ds.h"
#include "settings.h"
#include "stream.h"
#include "test.h"

/* Row 7-13: the New 3DS's speed (n3ds.h) and the settings' NEW 3DS SPEED
 * row, and ZL and ZR on the hotbar (hotbar_keys()). The system's calls are
 * stood in for here: what would have been asked is counted. */

static bool s_is_new;
static bool s_is_big; /* with the extended memory (view-) */
static int s_calls;   /* speedup() calls */
static int s_last;    /* the last one's on, -1 for none */

static bool stub_is_new(void)
{
    return s_is_new;
}

static void stub_speedup(bool on)
{
    s_calls++;
    s_last = on ? 1 : 0;
}

static bool stub_big(void)
{
    return s_is_big;
}

/* Row 9-10: plenty of heap and linear memory, so view 8 fits. */
static size_t stub_heap(void)
{
    return 64u * 1024u * 1024u;
}

static size_t stub_linear(void)
{
    return 60u * 1024u * 1024u;
}

static const N3dsHw STUB = { stub_is_new, stub_speedup, stub_big, stub_heap, stub_linear };

/* A New 3DS (or an old one), nothing asked yet. */
static void hw(bool is_new)
{
    s_is_new = is_new;
    s_is_big = false;
    s_calls = 0;
    s_last = -1;
    n3ds_use(&STUB);
}

static void test_speed_calls(void)
{
    hw(true);
    CHECK_EQ_INT(n3ds_new(), 1);
    CHECK_EQ_INT(s_calls, 0);
    /* The first call always tells the system, then only a change does. */
    CHECK_EQ_INT(n3ds_speed(true), 1);
    CHECK_EQ_INT(s_calls == 1 && s_last == 1, 1);
    CHECK_EQ_INT(n3ds_speed(true), 0);
    CHECK_EQ_INT(s_calls, 1);
    CHECK_EQ_INT(n3ds_speed(false), 1);
    CHECK_EQ_INT(s_calls == 2 && s_last == 0, 1);
    CHECK_EQ_INT(n3ds_speed(false), 0);
    CHECK_EQ_INT(n3ds_speed(true), 1);
    CHECK_EQ_INT(s_calls == 3 && s_last == 1, 1);
    /* Off first: still told (the system may have been left on). */
    hw(true);
    CHECK_EQ_INT(n3ds_speed(false), 1);
    CHECK_EQ_INT(s_calls == 1 && s_last == 0, 1);
    /* An old 3DS: never asked, whatever the setting. */
    hw(false);
    CHECK_EQ_INT(n3ds_new(), 0);
    CHECK_EQ_INT(n3ds_speed(true) || n3ds_speed(false) || n3ds_speed(true), 0);
    CHECK_EQ_INT(s_calls, 0);
    /* None handed in: an old 3DS too. */
    n3ds_use(NULL);
    CHECK_EQ_INT(n3ds_new() || n3ds_speed(true), 0);
}

/* A New 3DS with (big) or without the extended memory. */
static void hw_mem(bool is_new, bool big)
{
    hw(is_new);
    s_is_big = big;
    n3ds_use(&STUB);
}

/* A settings struct as start-up makes it on this hardware, view kept as `kept`. */
static int started_with(bool is_new, bool big, int kept_view)
{
    Settings s;
    SaveSettings kept;

    hw_mem(is_new, big);
    settings_init(&s);
    settings_keep(&s, &kept);
    kept.view = kept_view;
    settings_take(&s, &kept);
    settings_hardware(&s);
    return s.view;
}

/* How far the view slider goes up from the default, and what it reads. */
static int slider_top(bool is_new, bool big)
{
    Settings s;
    int k;

    hw_mem(is_new, big);
    settings_init(&s);
    settings_hardware(&s);
    s.row = SETTINGS_VIEW;
    for (k = 0; k < 10; k++)
        settings_step(&s, 1);
    return s.view;
}

/* view- (12-01): the view slider goes one step further only where the
 * extended memory is really there, and a view kept where it was is clamped
 * down where it is not. */
static void test_view_per_model(void)
{
    Settings s;
    char text[SETTINGS_TEXT];
    int k;

    CHECK_EQ_INT(slider_top(false, false), STREAM_VIEW_MAX);               /* an old 3DS */
    CHECK_EQ_INT(slider_top(true, false), STREAM_VIEW_MAX);                /* New, no extended memory */
    CHECK_EQ_INT(slider_top(true, true), STREAM_VIEW_MAX_NEW);             /* New with it */
    CHECK_EQ_INT(slider_top(false, true), STREAM_VIEW_MAX);                /* never on an old 3DS */
    hw_mem(true, true);
    settings_init(&s);
    settings_hardware(&s);
    settings_value_text(&s, SETTINGS_VIEW, text);
    CHECK_EQ_INT(strcmp(text, "3"), 0);
    s.row = SETTINGS_VIEW;
    for (k = 0; k < 10; k++)
        settings_step(&s, 1);
    settings_value_text(&s, SETTINGS_VIEW, text);
    CHECK_EQ_INT(strcmp(text, "8"), 0);
    for (k = 0; k < 10; k++)
        settings_step(&s, -1);
    CHECK_EQ_INT(s.view, STREAM_VIEW_MIN);
    /* The longest view kept, then loaded on each. */
    CHECK_EQ_INT(started_with(true, true, STREAM_VIEW_MAX_NEW), STREAM_VIEW_MAX_NEW);
    CHECK_EQ_INT(started_with(true, false, STREAM_VIEW_MAX_NEW), STREAM_VIEW_MAX);
    CHECK_EQ_INT(started_with(false, false, STREAM_VIEW_MAX_NEW), STREAM_VIEW_MAX);
    CHECK_EQ_INT(started_with(false, true, STREAM_VIEW_MAX_NEW), STREAM_VIEW_MAX);
    CHECK_EQ_INT(started_with(false, false, STREAM_VIEW_MAX - 1), STREAM_VIEW_MAX - 1);
    CHECK_EQ_INT(started_with(true, true, STREAM_VIEW_MIN), STREAM_VIEW_MIN);
    CHECK_EQ_INT(n3ds_big_memory(), 1);
    hw_mem(false, true);
    CHECK_EQ_INT(n3ds_big_memory(), 0);
    n3ds_use(NULL);
    CHECK_EQ_INT(n3ds_big_memory(), 0);
}

static void test_settings_speed(void)
{
    Settings s;
    SaveSettings kept;

    settings_init(&s);
    CHECK_EQ_INT(s.speed == true && s.new3ds == false, 1); /* on out of the box */

    /* Start-up on a New 3DS: the kept setting goes to the system at once. */
    hw(true);
    settings_keep(&s, &kept);
    kept.speed = false;
    settings_init(&s);
    settings_take(&s, &kept);
    CHECK_EQ_INT(s.speed, 0);
    CHECK_EQ_INT(settings_hardware(&s), 1);
    CHECK_EQ_INT(s.new3ds, 1);
    CHECK_EQ_INT(s_calls == 1 && s_last == 0, 1);
    hw(true);
    kept.speed = true;
    settings_take(&s, &kept);
    CHECK_EQ_INT(settings_hardware(&s), 1);
    CHECK_EQ_INT(s_calls == 1 && s_last == 1, 1);
    /* Each frame the settings are open: told only when it changes. */
    CHECK_EQ_INT(settings_hardware(&s) || settings_hardware(&s), 0);
    CHECK_EQ_INT(s_calls, 1);
    s.open = true;
    s.row = SETTINGS_SPEED;
    CHECK_EQ_INT(settings_step(&s, 1), 1); /* D-pad right flips it */
    CHECK_EQ_INT(s.speed, 0);
    CHECK_EQ_INT(settings_hardware(&s), 1);
    CHECK_EQ_INT(s_calls == 2 && s_last == 0, 1);
    CHECK_EQ_INT(settings_press(&s), 1); /* A flips it */
    CHECK_EQ_INT(settings_hardware(&s), 1);
    CHECK_EQ_INT(s_calls == 3 && s_last == 1, 1);
    s.row = SETTINGS_VIEW; /* a tap on its left arrow */
    CHECK_EQ_INT(settings_touch(&s, SETTINGS_LESS_X + 1,
                                SETTINGS_ROW_Y0 + SETTINGS_SPEED * SETTINGS_ROW_H + 1), 1);
    CHECK_EQ_INT(s.row == SETTINGS_SPEED && !s.speed, 1);
    CHECK_EQ_INT(settings_hardware(&s), 1);
    CHECK_EQ_INT(s_calls == 4 && s_last == 0, 1);
    {
        char text[SETTINGS_TEXT];

        settings_value_text(&s, SETTINGS_SPEED, text);
        CHECK_EQ_INT(strcmp(text, "OFF"), 0);
        s.speed = true;
        settings_value_text(&s, SETTINGS_SPEED, text);
        CHECK_EQ_INT(strcmp(text, "ON"), 0);
    }
    /* The kept copy carries it both ways. */
    s.speed = false;
    settings_keep(&s, &kept);
    CHECK_EQ_INT(kept.speed, 0);
    s.speed = true;
    settings_keep(&s, &kept);
    CHECK_EQ_INT(kept.speed, 1);
}

static void test_settings_old(void)
{
    Settings s;
    char text[SETTINGS_TEXT];

    hw(false);
    settings_init(&s);
    s.new3ds = true; /* whatever was there: settings_hardware() says */
    CHECK_EQ_INT(settings_hardware(&s), 0);
    CHECK_EQ_INT(s.new3ds, 0);
    s.open = true;
    s.row = SETTINGS_SPEED;
    /* Greyed: nothing changes it, and the system is never asked. */
    CHECK_EQ_INT(settings_step(&s, 1) || settings_step(&s, -1) || settings_press(&s), 0);
    CHECK_EQ_INT(settings_touch(&s, SETTINGS_MORE_X + 1,
                                SETTINGS_ROW_Y0 + SETTINGS_SPEED * SETTINGS_ROW_H + 1), 0);
    CHECK_EQ_INT(settings_touch(&s, SETTINGS_VALUE_X,
                                SETTINGS_ROW_Y0 + SETTINGS_SPEED * SETTINGS_ROW_H + 1), 0);
    CHECK_EQ_INT(s.speed, 1);
    CHECK_EQ_INT(settings_hardware(&s), 0);
    CHECK_EQ_INT(s_calls, 0);
    settings_value_text(&s, SETTINGS_SPEED, text);
    CHECK_EQ_INT(strcmp(text, "--"), 0);
    /* fxi-: it fits between where the arrow boxes would be, clear of
     * the row's name and the screen's edge. */
    CHECK_EQ_INT(SETTINGS_VALUE_X - font_text_width(text, 2) / 2 >= SETTINGS_LESS_X + SETTINGS_ARROW_W, 1);
    CHECK_EQ_INT(SETTINGS_VALUE_X + font_text_width(text, 2) / 2 <= SETTINGS_MORE_X, 1);
    CHECK_EQ_INT(SETTINGS_LABEL_X + font_text_width("NEW 3DS SPEED", 2) < SETTINGS_LESS_X, 1);
    /* The rows either side still work, and the list still goes past it. */
    settings_move(&s, 1);
    CHECK_EQ_INT(s.row, SETTINGS_CONTROLS);
    settings_move(&s, -2);
    CHECK_EQ_INT(s.row, SETTINGS_INVERT);
    CHECK_EQ_INT(settings_step(&s, 1) && s.invert, 1);
}

static void test_hotbar_keys(void)
{
    Hotbar hb;
    KeyMap m;
    int i;

    hotbar_init(&hb);
    CHECK_EQ_INT(hb.chosen, 0);
    CHECK_EQ_INT(hotbar_keys(&hb, KEYMAP_BIT_ZR), 1);
    CHECK_EQ_INT(hb.chosen, 1);
    CHECK_EQ_INT(hotbar_keys(&hb, KEYMAP_BIT_ZL), 1);
    CHECK_EQ_INT(hb.chosen, 0);
    /* Round from one end to the other, both ways. */
    CHECK_EQ_INT(hotbar_keys(&hb, KEYMAP_BIT_ZL), 1);
    CHECK_EQ_INT(hb.chosen, HOTBAR_SLOTS - 1);
    CHECK_EQ_INT(hotbar_keys(&hb, KEYMAP_BIT_ZR), 1);
    CHECK_EQ_INT(hb.chosen, 0);
    for (i = 0; i < HOTBAR_SLOTS; i++)
        hotbar_keys(&hb, KEYMAP_BIT_ZR);
    CHECK_EQ_INT(hb.chosen, 0);
    /* Both at once, or neither (other keys): nothing. */
    hb.chosen = 4;
    CHECK_EQ_INT(hotbar_keys(&hb, KEYMAP_BIT_ZL | KEYMAP_BIT_ZR), 0);
    CHECK_EQ_INT(hotbar_keys(&hb, 0xFFFFFFFFu & ~(KEYMAP_BIT_ZL | KEYMAP_BIT_ZR)), 0);
    CHECK_EQ_INT(hb.chosen, 4);

    /* Out of the box ZL and ZR are the slot keys, and nothing else moved. */
    keymap_default(&m);
    CHECK_EQ_INT(m.button[KEYMAP_SLOT_PREV], KEYMAP_ZL);
    CHECK_EQ_INT(m.button[KEYMAP_SLOT_NEXT], KEYMAP_ZR);
    CHECK_EQ_INT(m.button[KEYMAP_BREAK] == KEYMAP_R && m.button[KEYMAP_PLACE] == KEYMAP_L, 1);
    CHECK_EQ_INT(m.button[KEYMAP_SNEAK], KEYMAP_DDOWN);
    CHECK_EQ_INT(keymap_valid(m.button), 1);
    CHECK_EQ_INT(hotbar_keys(&hb, keymap_apply(&m, KEYMAP_BIT_ZR)), 1);
    CHECK_EQ_INT(hb.chosen, 5);
    /* An old 3DS: NEXT SLOT given D-pad Up, PREVIOUS SLOT D-pad Left. */
    CHECK_EQ_INT(keymap_assign(&m, KEYMAP_SLOT_NEXT, KEYMAP_DUP), 1);
    CHECK_EQ_INT(keymap_assign(&m, KEYMAP_SLOT_PREV, KEYMAP_DLEFT), 1);
    CHECK_EQ_INT(hotbar_keys(&hb, keymap_apply(&m, KEYMAP_BIT_DUP)), 1);
    CHECK_EQ_INT(hb.chosen, 6);
    CHECK_EQ_INT(hotbar_keys(&hb, keymap_apply(&m, KEYMAP_BIT_DLEFT)), 1);
    CHECK_EQ_INT(hb.chosen, 5);
    CHECK_EQ_INT(hotbar_keys(&hb, keymap_apply(&m, KEYMAP_BIT_ZR | KEYMAP_BIT_ZL)), 0);
    /* ZR given to BREAK: it breaks (reads as R), and the R it had is free. */
    keymap_default(&m);
    CHECK_EQ_INT(keymap_assign(&m, KEYMAP_BREAK, KEYMAP_ZR), 1);
    CHECK_EQ_INT(m.button[KEYMAP_SLOT_NEXT], KEYMAP_R);
    CHECK_EQ_INT(keymap_apply(&m, KEYMAP_BIT_ZR) == KEYMAP_BIT_R, 1);
    CHECK_EQ_INT(keymap_apply(&m, KEYMAP_BIT_R) == KEYMAP_BIT_ZR, 1);
}

void test_n3ds(void)
{
    test_speed_calls();
    test_settings_speed();
    test_view_per_model();
    test_settings_old();
    test_hotbar_keys();
    n3ds_use(NULL); /* leave no stub behind */
    stream_cache_ring(0); /* settings_hardware() set it */
}
