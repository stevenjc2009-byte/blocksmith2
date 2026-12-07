#include "settings.h"

#include <string.h>

/* v0.4.0's MORE SETTINGS page (settings.h): its rows, keys and touches;
 * settings_draw.c draws it. */

bool settings_more_tab_hit(int x, int y)
{
    return x >= SETTINGS_MORE_TAB_X && x < SETTINGS_MORE_TAB_X + SETTINGS_MORE_TAB_W &&
           y >= SETTINGS_MORE_TAB_Y && y < SETTINGS_MORE_TAB_Y + SETTINGS_MORE_TAB_H;
}

void settings_more_open(Settings *s)
{
    s->more_page = true;
    s->more_row = 0;
}

/* The chosen row's value a step down (by -1) or up (1); true if it changed. */
static bool step(Settings *s, int by)
{
    (void)by; /* an ON/OFF row flips either way */
    switch (s->more_row) {
    case SETTINGS_MORE_TEXT: /* FEAT-2: ON or OFF */
        s->big_text = !s->big_text;
        return true;
    default:
        return false;
    }
}

bool settings_more_key(Settings *s, uint32_t down)
{
    if ((down & KEYMAP_BIT_DUP) && s->more_row > 0)
        s->more_row--;
    if ((down & KEYMAP_BIT_DDOWN) && s->more_row < SETTINGS_MORE_ROWS - 1)
        s->more_row++;
    if (down & (KEYMAP_BIT_B | KEYMAP_BIT_R)) { /* back to the list */
        s->more_page = false;
        return false;
    }
    if (down & KEYMAP_BIT_DLEFT)
        return step(s, -1);
    if (down & (KEYMAP_BIT_DRIGHT | KEYMAP_BIT_A))
        return step(s, 1);
    return false;
}

bool settings_more_touch(Settings *s, int x, int y)
{
    int r = settings_row_at(y);

    if (r < 0 || r >= SETTINGS_MORE_ROWS) { /* off the rows: back to the list */
        s->more_page = false;
        return false;
    }
    s->more_row = r;
    if (x < SETTINGS_LESS_X) /* its name: only chosen */
        return false;
    return step(s, x < SETTINGS_LESS_X + SETTINGS_ARROW_W ? -1 : 1);
}

void settings_more_value_text(const Settings *s, int r, char *text)
{
    switch (r) {
    case SETTINGS_MORE_TEXT:
        strcpy(text, s->big_text ? "ON" : "OFF");
        break;
    default:
        strcpy(text, "");
        break;
    }
}
