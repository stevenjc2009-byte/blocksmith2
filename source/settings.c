#include "settings.h"

#include <string.h>

#include "n3ds.h"

/* The settings screen's choices (settings.h); settings_draw.c draws it. */

#define LOOK_DEG_BASE 40.0f /* look speed 0 would be this many degrees a second... */
#define LOOK_DEG_STEP 16.0f /* ...and each step adds this: 5 is 120, as before row 7-02 */

void settings_init(Settings *s)
{
    s->open = false;
    s->controls = false;
    s->stats_page = false;
    s->goals = false;
    s->more = false;
    s->row = SETTINGS_VIEW;
    s->view = STREAM_VIEW_DEFAULT;
    s->music = SETTINGS_VOLUME_MAX;
    s->sound = SETTINGS_VOLUME_MAX;
    s->fps = true;
    s->look = SETTINGS_LOOK_DEFAULT;
    s->invert = false;
    s->speed = true; /* row 7-13 */
    s->overlap = false; /* OPT-3: as before it */
    s->new3ds = false;
    s->bigmem = false;
    s->view_max = STREAM_VIEW_MAX;
    keymap_default(&s->keys);
    s->key_row = 0;
    s->waiting = false;
    s->stats = NULL;
    s->camera = 0; /* row 7-08: first person */
    s->pack_page = false; /* row 7-12 */
    s->pack[0] = '\0';
    s->pack_status = TEXPACK_BUILTIN;
    s->pack_ask = SETTINGS_PACK_NONE;
    s->pack_row = 0;
    s->pack_count = 0;
    s->outfit_page = false; /* row 7-09 */
    s->outfit_row = 0;
    outfit_default(s->outfit);
    s->outfit_changed = false;
    photo_init(&s->photo); /* row 7-11 */
    s->hints = 0; /* FEAT-1: every hint still to come */
    s->more_page = false; /* v0.4.0 */
    s->more_row = 0;
    s->big_text = false; /* FEAT-2 */
    s->fov = SETTINGS_FOV_DEFAULT; /* FEAT-11 */
    s->dead = SETTINGS_DEAD_DEFAULT; /* FEAT-3 */
}

int settings_row_at(int y)
{
    if (y < SETTINGS_ROW_Y0 || y >= SETTINGS_ROW_Y0 + SETTINGS_ROWS * SETTINGS_ROW_H)
        return -1;
    return (y - SETTINGS_ROW_Y0) / SETTINGS_ROW_H;
}

/* v moved by `by`, kept within lo .. hi; true (and *v set) if it changed. */
static bool nudge(int *v, int by, int lo, int hi)
{
    int to = *v + by;

    to = to < lo ? lo : to > hi ? hi : to;
    if (to == *v)
        return false;
    *v = to;
    return true;
}

static bool flip(bool *v, int by)
{
    if (by == 0)
        return false;
    *v = !*v;
    return true;
}

/* The controls, stats or textures page is up over the list. */
static bool paged(const Settings *s)
{
    return s->controls || s->stats_page || s->pack_page || s->outfit_page || s->more_page;
}

bool settings_step(Settings *s, int by)
{
    if (paged(s))
        return false;
    switch (s->row) {
    case SETTINGS_VIEW:
        return nudge(&s->view, by, STREAM_VIEW_MIN, s->view_max);
    case SETTINGS_MUSIC:
        return nudge(&s->music, by, 0, SETTINGS_VOLUME_MAX);
    case SETTINGS_SOUND:
        return nudge(&s->sound, by, 0, SETTINGS_VOLUME_MAX);
    case SETTINGS_FPS:
        return flip(&s->fps, by);
    case SETTINGS_LOOK:
        return nudge(&s->look, by, SETTINGS_LOOK_MIN, SETTINGS_LOOK_MAX);
    case SETTINGS_INVERT:
        return flip(&s->invert, by);
    case SETTINGS_SPEED: /* row 7-13: an old 3DS has no such speed */
        return s->new3ds && flip(&s->speed, by);
    case SETTINGS_OVERLAP: /* OPT-3 */
        return flip(&s->overlap, by);
    default:
        return false;
    }
}

void settings_move(Settings *s, int by)
{
    if (!paged(s))
        nudge(&s->row, by, 0, SETTINGS_ROWS - 1);
}

bool settings_press(Settings *s)
{
    if (paged(s))
        return false;
    if (s->row == SETTINGS_OUTFIT) { /* row 7-09 */
        settings_outfit_open(s);
        return false;
    }
    if (s->row == SETTINGS_TEXTURES) { /* row 7-12 */
        settings_pack_open(s);
        return false;
    }
    if (s->row == SETTINGS_STATS) { /* row 7-06 */
        s->stats_page = true;
        s->goals = false; /* row 7-07: it opens on the stats */
        s->more = false;
        return false;
    }
    if (s->row == SETTINGS_CONTROLS) {
        s->controls = true;
        s->key_row = 0;
        s->waiting = false;
        return false;
    }
    if (s->row == SETTINGS_FPS || s->row == SETTINGS_INVERT || s->row == SETTINGS_SPEED ||
        s->row == SETTINGS_OVERLAP)
        return settings_step(s, 1);
    return false;
}

bool settings_touch(Settings *s, int x, int y)
{
    int r = settings_row_at(y);

    if (s->controls)
        return settings_key_touch(s, x, y);
    if (s->more_page) /* v0.4.0 */
        return settings_more_touch(s, x, y);
    if (s->outfit_page) /* row 7-09 */
        return settings_outfit_touch(s, x, y);
    if (s->pack_page) { /* row 7-12 */
        settings_pack_touch(s, x, y);
        return false;
    }
    if (s->stats_page) { /* row 7-06: a tap goes back; row 7-07: on the title, turns over */
        if (y < SETTINGS_STATS_Y0)
            settings_turn(s);
        else
            s->stats_page = false;
        return false;
    }
    if (photo_tab_hit(x, y)) { /* row 7-11 */
        settings_photo(s);
        return false;
    }
    if (settings_more_tab_hit(x, y)) { /* v0.4.0 */
        settings_more_open(s);
        return false;
    }
    if (r < 0)
        return false;
    s->row = r;
    if (r >= SETTINGS_CONTROLS) /* CONTROLS, STATS, TEXTURES and CHARACTER open a page */
        return settings_press(s);
    if (x < SETTINGS_LESS_X) /* its name: only chosen */
        return false;
    if (x < SETTINGS_LESS_X + SETTINGS_ARROW_W)
        return settings_step(s, -1);
    if (x >= SETTINGS_MORE_X)
        return settings_step(s, 1);
    return settings_press(s); /* the value: flips an ON/OFF row */
}

void settings_turn(Settings *s)
{
    if (!s->more) {
        s->more = true;
        return;
    }
    s->more = false;
    s->goals = !s->goals;
}

void settings_toggle(Settings *s)
{
    s->open = !s->open;
    s->controls = false;
    s->stats_page = false;
    s->goals = false;
    s->more = false;
    s->pack_page = false;
    s->outfit_page = false;
    s->more_page = false; /* v0.4.0 */
    s->waiting = false;
}

void settings_photo(Settings *s)
{
    if (!paged(s))
        s->photo.ask = true;
}

void settings_select(Settings *s)
{
    if (s->photo.on)
        photo_leave(&s->photo);
    else
        settings_toggle(s);
}

bool settings_photo_step(Settings *s, const Camera *at, bool dead)
{
    Photo *p = &s->photo;

    if (p->ask && !dead) {
        if (s->open)
            settings_toggle(s);
        photo_enter(p, at); /* the ask cleared */
    }
    if (p->quit || dead)
        photo_leave(p);
    return p->on;
}

float settings_look_deg(const Settings *s)
{
    return LOOK_DEG_BASE + LOOK_DEG_STEP * (float)s->look;
}

float settings_music_gain(const Settings *s)
{
    return (float)s->music / SETTINGS_VOLUME_MAX;
}

float settings_sound_gain(const Settings *s)
{
    return (float)s->sound / SETTINGS_VOLUME_MAX;
}

bool settings_hardware(Settings *s)
{
    s->new3ds = n3ds_new();
    s->bigmem = n3ds_big_memory();
    s->view_max = s->bigmem ? n3ds_view_max() : STREAM_VIEW_MAX; /* row 9-10 */
    if (s->view > s->view_max) /* kept where the memory was bigger */
        s->view = s->view_max;
    stream_cache_ring(s->bigmem ? n3ds_keep_ring() : 0);
    return n3ds_speed(s->speed);
}

void settings_keep(const Settings *s, SaveSettings *kept)
{
    kept->view = s->view;
    kept->music = s->music;
    kept->sound = s->sound;
    kept->fps = s->fps;
    kept->look = s->look;
    kept->invert = s->invert;
    kept->speed = s->speed;
    kept->overlap = s->overlap; /* OPT-3 */
    memcpy(kept->keys, s->keys.button, sizeof kept->keys);
    kept->camera = s->camera; /* row 7-08 */
    memcpy(kept->pack, s->pack, sizeof kept->pack);
    memcpy(kept->outfit, s->outfit, sizeof kept->outfit); /* row 7-09 */
    kept->hints = s->hints; /* FEAT-1 */
    kept->big_text = s->big_text; /* FEAT-2 */
    kept->fov = (uint8_t)s->fov; /* FEAT-11 */
    kept->dead = (uint8_t)s->dead; /* FEAT-3 */
}

void settings_take(Settings *s, const SaveSettings *kept)
{
    s->view = kept->view;
    s->music = kept->music;
    s->sound = kept->sound;
    s->fps = kept->fps;
    s->look = kept->look;
    s->invert = kept->invert;
    s->speed = kept->speed;
    s->overlap = kept->overlap; /* OPT-3 */
    if (keymap_valid(kept->keys))
        memcpy(s->keys.button, kept->keys, sizeof kept->keys);
    if (kept->camera >= 0 && kept->camera < SAVE_CAMERA_MODES) /* row 7-08 */
        s->camera = kept->camera;
    if (memchr(kept->pack, '\0', sizeof kept->pack) != NULL &&
        (kept->pack[0] == '\0' || texpack_name_valid(kept->pack)))
        memcpy(s->pack, kept->pack, sizeof s->pack); /* row 7-12 */
    if (outfit_valid(kept->outfit)) /* row 7-09 */
        memcpy(s->outfit, kept->outfit, sizeof s->outfit);
    s->hints = kept->hints; /* FEAT-1 */
    s->big_text = kept->big_text == 1; /* FEAT-2 */
    if (kept->fov >= SETTINGS_FOV_MIN && kept->fov <= SETTINGS_FOV_MAX) /* FEAT-11 */
        s->fov = kept->fov;
    if (kept->dead >= SETTINGS_DEAD_MIN && kept->dead <= SETTINGS_DEAD_MAX) /* FEAT-3 */
        s->dead = kept->dead;
}

/* n (0..99) as digits, no printf (it would pull about 50 KB into the game). */
static void number(char *text, int n)
{
    if (n >= 10)
        *text++ = (char)('0' + n / 10);
    text[0] = (char)('0' + n % 10);
    text[1] = '\0';
}

void settings_value_text(const Settings *s, int r, char *text)
{
    switch (r) {
    case SETTINGS_VIEW:
        number(text, s->view);
        break;
    case SETTINGS_MUSIC:
        number(text, s->music);
        break;
    case SETTINGS_SOUND:
        number(text, s->sound);
        break;
    case SETTINGS_FPS:
        strcpy(text, s->fps ? "ON" : "OFF");
        break;
    case SETTINGS_LOOK:
        number(text, s->look);
        break;
    case SETTINGS_INVERT:
        strcpy(text, s->invert ? "ON" : "OFF");
        break;
    case SETTINGS_SPEED:
        strcpy(text, !s->new3ds ? "--" /* the font has no slash; fits between the boxes */ : s->speed ? "ON" : "OFF");
        break;
    case SETTINGS_OVERLAP: /* OPT-3 */
        strcpy(text, s->overlap ? "ON" : "OFF");
        break;
    default:
        strcpy(text, "OPEN");
        break;
    }
}
