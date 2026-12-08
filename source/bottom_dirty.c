#include <string.h>

#include "bottom_dirty.h"
#include "buildui.h"
#include "compass.h"
#include "infopanel.h"
#include "item_clock.h"
#include "sky.h"
#include "netchat.h"
#include "trade_ui.h"

/* OPT-7 (12-02): the bottom screen drawn only when it changed
 * (bottom_dirty.h). */

/* FNV-1a over n bytes. */
static uint32_t mix(uint32_t h, const void *p, size_t n)
{
    const unsigned char *b = p;
    size_t i;

    for (i = 0; i < n; i++) {
        h ^= b[i];
        h *= 16777619u;
    }
    return h;
}

static uint32_t mix_int(uint32_t h, int v)
{
    return mix(h, &v, sizeof v);
}

/* The compass (compass_draw_bgr8()): its words, facing and needle. */
static uint32_t mix_compass(uint32_t h, const MapTab *m)
{
    char text[COMPASS_TEXT_LEN];
    int dx, dy;

    memset(text, 0, sizeof text);
    compass_text(m->x, m->y, m->z, text);
    h = mix(h, text, sizeof text);
    h = mix_int(h, compass_facing(m->yaw));
    compass_needle(m->yaw, COMPASS_NEEDLE, &dx, &dy);
    h = mix_int(mix_int(h, dx), dy);
    compass_needle(m->yaw, COMPASS_TAIL, &dx, &dy);
    return mix_int(mix_int(h, dx), dy);
}

uint32_t bottom_key(const BottomParts *bp, SaveUiMessage msg, int fps_shown, bool *always)
{
    const Hotbar *hb = bp->hotbar;
    uint32_t h = 2166136261u;
    int i;

    *always = bp->settings->open || bottom_dead(bp) || bp->settings->photo.on || bp->bag->open ||
              bp->craft->open || bp->craft->drag != CRAFT_NONE || bp->picker->open ||
              build_get()->open || (bp->chest != NULL && bp->chest->open) || trade_ui_get()->open ||
              (bp->map != NULL && bp->map->open);
    h = mix_int(h, (int)bp->rules->mode);
    for (i = 0; i < HOTBAR_SLOTS; i++)
        h = mix_int(mix_int(h, hb->block[i]), hb->count[i]);
    h = mix_int(h, hb->chosen);
    if (bp->rules->mode != GAMEMODE_CREATIVE) { /* hud.h: hearts, food, experience */
        h = mix_int(mix_int(h, bp->survival->health), bp->survival->food);
        h = mix_int(mix_int(h, bp->survival->xp_level), bp->survival->xp_points);
    }
    h = mix_int(h, bp->map != NULL);
    if (bp->map != NULL)
        h = mix_compass(h, bp->map);
    h = mix_int(h, bp->daytime != NULL && clock_held(hb) ? clock_minute(*bp->daytime) : -1); /* ITM-3: only while held */
    h = mix_int(h, bp->daytime != NULL ? infopanel_period(*bp->daytime) * SKY_MOON_DAYS + sky_moon_phase(*bp->daytime)
                                       : -1); /* FEAT-5 */
    h = mix_int(h, bp->chat != NULL);
    if (bp->chat != NULL) {
        h = mix_int(h, bp->chat->n);
        for (i = 0; i < bp->chat->n; i++)
            h = mix(h, bp->chat->line[i], strlen(bp->chat->line[i]) + 1);
    }
    h = mix_int(h, bp->online);
    h = mix_int(h, (int)msg);
    h = mix_int(h, bp->settings->fps);
    if (bp->settings->fps) {
        h = mix_int(h, fps_shown);
        if (bp->fps_stats != NULL) /* PERF-1: they change as the count does, once a second */
            h = mix(h, bp->fps_stats, sizeof *bp->fps_stats);
    }
    return mix(h, &bp->atlas, sizeof bp->atlas);
}

void bottom_dirty_init(BottomDirty *d)
{
    memset(d, 0, sizeof *d);
}

void bottom_dirty_force(BottomDirty *d)
{
    d->have = false;
}

bool bottom_dirty_step(BottomDirty *d, uint32_t key, bool always)
{
    if (always || !d->have || key != d->key)
        d->left = BOTTOM_DIRTY_BUFFERS;
    d->key = key;
    d->have = !always; /* the plain screen after: drawn twice, its key or not */
    if (d->left == 0 && ++d->quiet >= BOTTOM_DIRTY_REFRESH)
        d->left = BOTTOM_DIRTY_BUFFERS;
    if (d->left == 0)
        return false;
    d->left--;
    d->quiet = 0;
    return true;
}
