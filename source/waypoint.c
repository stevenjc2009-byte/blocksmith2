#include "waypoint.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "netname.h"

/* UI-1: waypoints (waypoint.h). */

static Waypoints s_live;

static const int k_rgb[NET_MARK_COLORS] = {
    0x40A0FF, /* blue */
    0xFFD020, /* yellow */
    0x40E060, /* green */
    0xFF60D0, /* pink */
    0xA060FF, /* purple */
    0x40E0E0, /* cyan */
    0xFF8030, /* orange */
    0xC8C8C8, /* grey */
};

Waypoints *waypoints_live(void)
{
    return &s_live;
}

void waypoints_clear(Waypoints *wp)
{
    memset(wp, 0, sizeof *wp);
}

void waypoints_others_clear(Waypoints *wp)
{
    memset(wp->other, 0, sizeof wp->other);
}

int waypoints_free(const Waypoints *wp)
{
    int i;

    for (i = 0; i < WP_OWN; i++)
        if (!wp->own[i].live)
            return i;
    return -1;
}

int waypoints_near(const Waypoints *wp, int dim, int x, int z)
{
    int i, best = -1, best_d = 0;

    for (i = 0; i < WP_OWN; i++) {
        const Waypoint *p = &wp->own[i];
        int dx = abs(p->x - x), dz = abs(p->z - z);

        if (!p->live || p->dim != dim || dx > WP_NEAR || dz > WP_NEAR)
            continue;
        if (best < 0 || dx + dz < best_d) {
            best = i;
            best_d = dx + dz;
        }
    }
    return best;
}

void waypoint_name_clean(const char *typed, int index, char out[NET_MARK_NAME + 1])
{
    char text[NET_CHAT_MAX + 1];
    int n;

    netname_chat(typed, text);
    text[NET_MARK_NAME] = '\0';
    n = (int)strlen(text);
    while (n > 0 && text[n - 1] == ' ')
        text[--n] = '\0';
    if (n == 0)
        snprintf(text, sizeof text, "MARK %d", index + 1);
    memcpy(out, text, NET_MARK_NAME);
    out[NET_MARK_NAME] = '\0';
}

static void to_mark(const Waypoint *p, int index, NetMark *out)
{
    memset(out, 0, sizeof *out);
    out->index = (uint8_t)index;
    if (p->live) {
        out->flags = (uint8_t)(NET_MARK_LIVE | (p->shared ? NET_MARK_SHARED : 0));
        out->color = p->color;
        out->dim = p->dim;
        out->x = p->x;
        out->z = p->z;
        memcpy(out->name, p->name, sizeof out->name);
    }
}

bool waypoints_answer(Waypoints *wp, int index, int answer, const char *typed, bool online, int dim, int x, int z,
                      NetMark *out)
{
    Waypoint *p;

    memset(out, 0, sizeof *out);
    if (index >= WP_OWN || (index >= 0 && !wp->own[index].live))
        return false;
    if (answer == WP_ANSWER_LEFT) {
        if (index < 0)
            return false; /* Cancel */
        memset(&wp->own[index], 0, sizeof wp->own[index]);
        to_mark(&wp->own[index], index, out);
        return true;
    }
    if (index < 0) {
        if ((index = waypoints_free(wp)) < 0)
            return false; /* no room */
        p = &wp->own[index];
        p->live = true;
        p->index = (uint8_t)index;
        p->color = (uint8_t)(index % NET_MARK_COLORS);
        p->dim = (uint8_t)dim;
        p->x = x;
        p->z = z;
    }
    p = &wp->own[index];
    p->shared = online && answer == WP_ANSWER_EVERYONE;
    waypoint_name_clean(typed, index, p->name);
    to_mark(p, index, out);
    return true;
}

static Waypoint *other_slot(Waypoints *wp, const NetMark *m, bool make)
{
    int i, free_at = -1;

    for (i = 0; i < WP_OTHER; i++) {
        Waypoint *p = &wp->other[i];

        if (p->live && p->index == m->index && strcmp(p->owner, m->owner) == 0)
            return p;
        if (!p->live && free_at < 0)
            free_at = i;
    }
    return make && free_at >= 0 ? &wp->other[free_at] : NULL;
}

void waypoints_heard(Waypoints *wp, const NetMark *m)
{
    Waypoint *p;
    bool mine = m->owner[0] == '\0';

    if (m->index >= WP_OWN)
        return;
    p = mine ? &wp->own[m->index] : other_slot(wp, m, m->flags != 0);
    if (p == NULL)
        return; /* gone and never known, or no room */
    memset(p, 0, sizeof *p);
    if (!(m->flags & NET_MARK_LIVE))
        return;
    p->live = true;
    p->shared = (m->flags & NET_MARK_SHARED) != 0;
    p->index = m->index;
    p->color = m->color;
    p->dim = m->dim;
    p->x = m->x;
    p->z = m->z;
    memcpy(p->name, m->name, sizeof p->name);
    if (!mine)
        memcpy(p->owner, m->owner, sizeof p->owner);
}

int waypoint_rgb(int color)
{
    return k_rgb[(unsigned)color % NET_MARK_COLORS];
}
