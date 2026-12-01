#include "settings.h"

#include "skin.h"

/* The character page's rows, keys and touches (row 7-09, settings.h);
 * outfit_draw.c draws it. The look chosen is painted into the atlas by
 * settings_outfit_apply(), on the PC tests' atlas or the game's. */

int settings_outfit_row_at(int y)
{
    if (y < SETTINGS_OUTFIT_Y0 || y >= SETTINGS_OUTFIT_Y0 + OUTFIT_PARTS * SETTINGS_OUTFIT_H)
        return -1;
    return (y - SETTINGS_OUTFIT_Y0) / SETTINGS_OUTFIT_H;
}

void settings_outfit_open(Settings *s)
{
    s->outfit_page = true;
    s->outfit_row = 0;
}

/* The chosen part's choice moved by `by`, round its list. */
static bool step(Settings *s, int by)
{
    outfit_step(s->outfit, s->outfit_row, by);
    s->outfit_changed = true;
    return true;
}

bool settings_outfit_key(Settings *s, uint32_t down)
{
    if (!s->outfit_page)
        return false;
    if ((down & KEYMAP_BIT_DUP) && s->outfit_row > 0)
        s->outfit_row--;
    if ((down & KEYMAP_BIT_DDOWN) && s->outfit_row < OUTFIT_PARTS - 1)
        s->outfit_row++;
    if (down & KEYMAP_BIT_B) {
        s->outfit_page = false;
        return false;
    }
    if (down & KEYMAP_BIT_DLEFT)
        return step(s, -1);
    if (down & (KEYMAP_BIT_DRIGHT | KEYMAP_BIT_A))
        return step(s, 1);
    return false;
}

bool settings_outfit_touch(Settings *s, int x, int y)
{
    int r = settings_outfit_row_at(y);

    if (!s->outfit_page)
        return false;
    if (r < 0) {
        s->outfit_page = false;
        return false;
    }
    s->outfit_row = r;
    if (x < SETTINGS_OUTFIT_LESS_X || x >= SETTINGS_OUTFIT_MORE_X + SETTINGS_OUTFIT_ARROW_W)
        return false; /* its name, or the figure: only chosen */
    return step(s, x < SETTINGS_OUTFIT_LESS_X + SETTINGS_OUTFIT_ARROW_W ? -1 : 1);
}

void settings_outfit_paint(const Settings *s, uint32_t *atlas)
{
    SkinLook look;

    outfit_look(s->outfit, &look);
    skin_paint(atlas, &look);
}

bool settings_outfit_apply(Settings *s, uint32_t *atlas)
{
    if (!s->outfit_changed)
        return false;
    s->outfit_changed = false;
    settings_outfit_paint(s, atlas);
    return true;
}
