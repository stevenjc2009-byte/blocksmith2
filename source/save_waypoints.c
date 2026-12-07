#include "save_waypoints.h"

#include <stdlib.h>
#include <string.h>

#include "save_internal.h"
#include "save_io.h"
#include "under.h"

/* waypoints.dat's packing and reading (save_waypoints.h, UI-1). */

#define WP_VERSION 1u
#define WP_FAR (1 << 25) /* a column farther than this is no world's */

void save_waypoints_pack(const Waypoints *wp, uint8_t out[SAVE_WP_SIZE])
{
    int i;

    memset(out, 0, SAVE_WP_SIZE);
    put32(out + 8, WP_OWN);
    for (i = 0; i < WP_OWN; i++) {
        const Waypoint *p = &wp->own[i];
        uint8_t *e = out + 12 + SAVE_WP_ENTRY * i;

        if (!p->live)
            continue;
        e[0] = (uint8_t)(1 | (p->shared ? 2 : 0));
        e[1] = p->color;
        e[2] = p->dim;
        put32(e + 4, (uint32_t)p->x);
        put32(e + 8, (uint32_t)p->z);
        memcpy(e + 12, p->name, strlen(p->name)); /* at most NET_MARK_NAME: 0s after */
    }
    seal_as(out, SAVE_WP_SIZE, "BS2Y", WP_VERSION);
}

bool save_waypoints_ok(const uint8_t *in, long n)
{
    return n == (long)SAVE_WP_SIZE && get32(in + 8) == WP_OWN && sealed_as(in, SAVE_WP_SIZE, "BS2Y", WP_VERSION);
}

/* Entry e into p: false if it is not one the game would make. */
static bool entry(const uint8_t *e, int index, Waypoint *p)
{
    int32_t x = (int32_t)get32(e + 4), z = (int32_t)get32(e + 8);
    int k;

    memset(p, 0, sizeof *p);
    if (e[0] == 0)
        return true; /* none here */
    if (e[0] > 3 || !(e[0] & 1) || e[1] >= NET_MARK_COLORS || e[2] > UNDER_BELOW || x <= -WP_FAR || x >= WP_FAR ||
        z <= -WP_FAR || z >= WP_FAR || e[12 + NET_MARK_NAME] != 0)
        return false;
    for (k = 0; k < NET_MARK_NAME && e[12 + k]; k++)
        p->name[k] = (char)e[12 + k];
    p->live = true;
    p->shared = (e[0] & 2) != 0;
    p->color = e[1];
    p->dim = e[2];
    p->x = x;
    p->z = z;
    p->index = (uint8_t)index;
    return true;
}

bool save_waypoints_unpack(const uint8_t *in, long n, Waypoints *wp)
{
    int i;

    memset(wp->own, 0, sizeof wp->own);
    if (!save_waypoints_ok(in, n))
        return false;
    for (i = 0; i < WP_OWN; i++)
        if (!entry(in + 12 + SAVE_WP_ENTRY * i, i, &wp->own[i])) {
            memset(wp->own, 0, sizeof wp->own);
            return false;
        }
    return true;
}

static bool file_ok(const uint8_t *buf, long n, void *arg)
{
    (void)arg;
    return save_waypoints_ok(buf, n);
}

bool save_waypoints_read(const SaveWorld *sw, Waypoints *wp)
{
    char path[SAVE_PATH_MAX];
    uint8_t buf[SAVE_WP_SIZE + 1]; /* a byte over: a longer file reads as too long */
    long n;

    memset(wp->own, 0, sizeof wp->own);
    if (!save_join(path, sw->dir, "waypoints.dat"))
        return false;
    n = save_read_file(path, buf, sizeof buf, file_ok, NULL);
    return n >= 0 && save_waypoints_unpack(buf, n, wp);
}

bool save_waypoints_job_add(SaveJob *j, const Waypoints *wp, const SaveWorld *sw)
{
    SaveJobFile *f;

    if (wp == NULL || sw == NULL)
        return true;
    if (j->n >= SAVE_JOB_FILES) {
        j->failed++;
        return false;
    }
    f = &j->file[j->n];
    memset(f, 0, sizeof *f);
    f->n = SAVE_WP_SIZE;
    if (!save_join(f->path, sw->dir, "waypoints.dat") || (f->data = malloc(f->n)) == NULL) {
        j->failed++;
        return false;
    }
    save_waypoints_pack(wp, f->data);
    j->n++;
    return true;
}
