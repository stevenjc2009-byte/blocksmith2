#include "settings.h"

/* The controls page's keys and touches (row 7-03, settings.h). */

int settings_key_row_at(int y)
{
    if (y < SETTINGS_KEY_Y0 || y >= SETTINGS_KEY_Y0 + SETTINGS_KEY_ROWS * SETTINGS_KEY_H)
        return -1;
    return (y - SETTINGS_KEY_Y0) / SETTINGS_KEY_H;
}

/* A on the chosen row: start its action waiting, or put every button back. */
static bool choose(Settings *s)
{
    KeyMap was = s->keys;
    int a;

    if (s->key_row != SETTINGS_KEY_RESET) {
        s->waiting = true;
        return false;
    }
    keymap_default(&s->keys);
    for (a = 0; a < KEYMAP_ACTIONS; a++)
        if (was.button[a] != s->keys.button[a])
            return true;
    return false;
}

bool settings_key(Settings *s, uint32_t down)
{
    if (s->more_page) /* v0.4.0: the MORE SETTINGS page's own */
        return settings_more_key(s, down);
    if (s->outfit_page) /* row 7-09: the character page's own */
        return settings_outfit_key(s, down);
    if (s->pack_page) { /* row 7-12: the textures page's own */
        settings_pack_key(s, down);
        return false;
    }
    if (s->stats_page) { /* row 7-06: B goes back to the list */
        if (down & KEYMAP_BIT_B)
            s->stats_page = false;
        else if (down & KEYMAP_BIT_R) /* row 7-07: the achievements, and back */
            settings_turn(s);
        return false;
    }
    if (!s->controls)
        return false;
    if (s->waiting) {
        int b = keymap_button_in(down);

        if (b < 0)
            return false;
        s->waiting = false;
        return keymap_assign(&s->keys, s->key_row, b);
    }
    if ((down & KEYMAP_BIT_DUP) && s->key_row > 0)
        s->key_row--;
    if ((down & KEYMAP_BIT_DDOWN) && s->key_row < SETTINGS_KEY_RESET)
        s->key_row++;
    if (down & KEYMAP_BIT_B) {
        s->controls = false;
        return false;
    }
    return (down & KEYMAP_BIT_A) ? choose(s) : false;
}

bool settings_key_touch(Settings *s, int x, int y)
{
    int r = settings_key_row_at(y);

    (void)x;
    if (s->waiting) {
        s->waiting = false;
        return false;
    }
    if (r < 0) {
        s->controls = false;
        return false;
    }
    s->key_row = r;
    return choose(s);
}
