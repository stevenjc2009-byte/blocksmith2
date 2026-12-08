#include "settings.h"

#include <string.h>

#define PI_F 3.14159265f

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
    int was;

    switch (s->more_row) {
    case SETTINGS_MORE_TEXT: /* FEAT-2: ON or OFF, either way */
        s->big_text = !s->big_text;
        return true;
    case SETTINGS_MORE_FOV: /* FEAT-11: from what is used, within what can be */
        was = s->fov;
        s->fov = settings_fov_used(s) + by * SETTINGS_FOV_STEP;
        s->fov = s->fov < SETTINGS_FOV_MIN ? SETTINGS_FOV_MIN : s->fov;
        s->fov = settings_fov_used(s);
        return s->fov != was;
    case SETTINGS_MORE_DEAD: /* FEAT-3: a New 3DS's C-stick only */
        was = s->dead;
        if (s->new3ds) {
            s->dead += by * SETTINGS_DEAD_STEP;
            s->dead = s->dead < SETTINGS_DEAD_MIN ? SETTINGS_DEAD_MIN : s->dead;
            s->dead = s->dead > SETTINGS_DEAD_MAX ? SETTINGS_DEAD_MAX : s->dead;
        }
        return s->dead != was;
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
    case SETTINGS_MORE_FOV: /* two digits: no printf (settings.c's number()) */
        text[0] = (char)('0' + settings_fov_used(s) / 10);
        text[1] = (char)('0' + settings_fov_used(s) % 10);
        text[2] = '\0';
        break;
    case SETTINGS_MORE_DEAD: /* FEAT-3: "--" with no C-stick */
        text[0] = s->new3ds ? (char)('0' + s->dead / 10) : '-';
        text[1] = s->new3ds ? (char)('0' + s->dead % 10) : '-';
        text[2] = '\0';
        break;
    default:
        strcpy(text, "");
        break;
    }
}

int settings_fov_used(const Settings *s)
{
    int hi = s->new3ds ? SETTINGS_FOV_MAX : SETTINGS_FOV_OLD_MAX;

    return s->fov < SETTINGS_FOV_MIN ? SETTINGS_FOV_MIN : s->fov > hi ? hi : s->fov;
}

float settings_fov_rad(const Settings *s)
{
    return (float)settings_fov_used(s) * PI_F / 180.0f;
}
