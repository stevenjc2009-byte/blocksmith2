#include "settings.h"

#include <string.h>

/* The textures page's rows, keys and touches (row 7-12, settings.h); what
 * it asks for is done by settings_pack_apply(), on the PC tests' folders
 * or the SD card's. settings_draw.c draws it. */

int settings_pack_rows(const Settings *s)
{
    return 1 + s->pack_count + 1; /* BUILT-IN, the packs, MAKE TEMPLATE */
}

int settings_pack_row_at(const Settings *s, int y)
{
    if (y < SETTINGS_PACK_Y0 || y >= SETTINGS_PACK_Y0 + settings_pack_rows(s) * SETTINGS_PACK_H)
        return -1;
    return (y - SETTINGS_PACK_Y0) / SETTINGS_PACK_H;
}

/* The row of the pack in use: 0 (BUILT-IN) for the game's own, or for a
 * pack not among those found. */
static int in_use_row(const Settings *s)
{
    int i;

    for (i = 0; s->pack[0] != '\0' && i < s->pack_count; i++)
        if (strcmp(s->packs[i], s->pack) == 0)
            return 1 + i;
    return 0;
}

bool settings_pack_in_use(const Settings *s, int r)
{
    return r == in_use_row(s) && (r > 0 || s->pack[0] == '\0');
}

void settings_pack_open(Settings *s)
{
    s->pack_page = true;
    s->pack_row = in_use_row(s);
    s->pack_ask = SETTINGS_PACK_SCAN;
}

/* A, or a tap, on the chosen row: use it, or write the template. */
static void use_row(Settings *s)
{
    int r = s->pack_row;

    if (r == settings_pack_rows(s) - 1) {
        s->pack_ask = SETTINGS_PACK_TEMPLATE;
        return;
    }
    if (r == 0)
        s->pack[0] = '\0';
    else
        memcpy(s->pack, s->packs[r - 1], sizeof s->pack);
    s->pack_ask = SETTINGS_PACK_USE; /* the same pack again reads it again */
}

void settings_pack_key(Settings *s, uint32_t down)
{
    if (!s->pack_page)
        return;
    if ((down & KEYMAP_BIT_DUP) && s->pack_row > 0)
        s->pack_row--;
    if ((down & KEYMAP_BIT_DDOWN) && s->pack_row < settings_pack_rows(s) - 1)
        s->pack_row++;
    if (down & KEYMAP_BIT_B) {
        s->pack_page = false;
        return;
    }
    if (down & KEYMAP_BIT_A)
        use_row(s);
}

void settings_pack_touch(Settings *s, int x, int y)
{
    int r = settings_pack_row_at(s, y);

    (void)x;
    if (!s->pack_page)
        return;
    if (r < 0) {
        s->pack_page = false;
        return;
    }
    s->pack_row = r;
    use_row(s);
}

void settings_pack_row_text(const Settings *s, int r, char *text)
{
    size_t i;

    if (r <= 0 || r >= settings_pack_rows(s) - 1) {
        strcpy(text, r == 0 ? "BUILT-IN" : "MAKE TEMPLATE");
        return;
    }
    for (i = 0; s->packs[r - 1][i] != '\0'; i++) { /* the font has capitals only */
        char c = s->packs[r - 1][i];

        text[i] = c >= 'a' && c <= 'z' ? (char)(c - 'a' + 'A') : c;
    }
    text[i] = '\0';
}

void settings_pack_scan(Settings *s, const char *root)
{
    s->pack_count = texpack_list(root, s->packs, TEXPACK_MAX);
    if (s->pack_row >= settings_pack_rows(s))
        s->pack_row = settings_pack_rows(s) - 1;
}

bool settings_pack_apply(Settings *s, const char *root, uint32_t *atlas)
{
    int ask = s->pack_ask;

    s->pack_ask = SETTINGS_PACK_NONE;
    switch (ask) {
    case SETTINGS_PACK_SCAN:
        settings_pack_scan(s, root);
        s->pack_row = in_use_row(s);
        return false;
    case SETTINGS_PACK_USE:
        s->pack_status = texpack_build(root, s->pack, atlas);
        settings_outfit_paint(s, atlas); /* row 7-09: the look wins over the pack's skin */
        return true;
    case SETTINGS_PACK_TEMPLATE:
        s->pack_status = texpack_write_template(root);
        settings_pack_scan(s, root);
        s->pack_row = settings_pack_rows(s) - 1; /* still on MAKE TEMPLATE */
        return false;
    default:
        return false;
    }
}
