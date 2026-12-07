#include "srv.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "waypoint.h"
#include "under.h"

/* UI-1: the players' waypoints on the server (srv_more.h), kept in
 * marks.txt in the world folder, a line each:
 *   "M <owner id> <index> <flags> <colour> <world> <x> <z> <name>\t<owner name>"
 * A private one is only ever sent back to its owner. */

#define MARK_LINE 96 /* a line of marks.txt, at most */
#define MARK_FAR (1LL << 25)

static int mark_index(const Server *s, const uint8_t id[NET_ID_BYTES], int index)
{
    int i;

    for (i = 0; i < s->ex.marks_n; i++)
        if (s->ex.marks[i].m.index == index && !memcmp(s->ex.marks[i].owner, id, NET_ID_BYTES))
            return i;
    return -1;
}

static void send_mark(SrvConn *to, const SrvMark *k, bool mine, bool gone)
{
    NetMark m = k->m;
    NetW w;

    snprintf(m.owner, sizeof m.owner, "%s", mine ? "" : k->who);
    if (gone)
        m.flags = 0;
    if (srv_send_begin(to, &w)) {
        net_put_mark(&w, NET_S_MARK, &m);
        srv_send_end(to, &w);
    }
}

/* k to every player but c (its owner). */
static void tell_others(Server *s, const SrvConn *c, const SrvMark *k, bool gone)
{
    int i;

    for (i = 0; i < NET_SLOTS; i++)
        if (s->player[i] && s->player[i] != c)
            send_mark(s->player[i], k, false, gone);
}

bool srv_mark_msg(Server *s, SrvConn *c, const uint8_t *p, int n)
{
    NetMark m;
    SrvMark *k;
    int at;
    bool was_shared;

    if (!net_get_mark(p, n, NET_C_MARK, &m))
        return false;
    if (c->tokens < 1.0f)
        return true; /* too many too fast: passed over */
    c->tokens -= 1.0f;
    at = mark_index(s, c->hello.id, m.index);
    was_shared = at >= 0 && (s->ex.marks[at].m.flags & NET_MARK_SHARED);
    if (!(m.flags & NET_MARK_LIVE)) {
        if (at < 0)
            return true;
        if (was_shared)
            tell_others(s, c, &s->ex.marks[at], true);
        s->ex.marks[at] = s->ex.marks[--s->ex.marks_n];
        s->ex.marks_dirty = true;
        return true;
    }
    if (at < 0) {
        if (s->ex.marks_n >= SRV_MARKS_MAX)
            return true; /* no room */
        at = s->ex.marks_n++;
    }
    k = &s->ex.marks[at];
    memset(k, 0, sizeof *k);
    memcpy(k->owner, c->hello.id, NET_ID_BYTES);
    snprintf(k->who, sizeof k->who, "%s", c->name);
    k->m = m;
    k->m.owner[0] = '\0';
    waypoint_name_clean(m.name, m.index, k->m.name); /* as the game does: its font only */
    s->ex.marks_dirty = true;
    if (m.flags & NET_MARK_SHARED)
        tell_others(s, c, k, false);
    else if (was_shared)
        tell_others(s, c, k, true);
    return true;
}

void srv_mark_join(Server *s, SrvConn *c)
{
    int i, told = 0;

    for (i = 0; i < s->ex.marks_n; i++) {
        SrvMark *k = &s->ex.marks[i];

        if (!memcmp(k->owner, c->hello.id, NET_ID_BYTES)) {
            if (strcmp(k->who, c->name)) {
                snprintf(k->who, sizeof k->who, "%s", c->name); /* the name it goes by now */
                s->ex.marks_dirty = true;
            }
            send_mark(c, k, true, false);
        }
    }
    for (i = 0; i < s->ex.marks_n && told < SRV_MARKS_JOIN; i++) {
        const SrvMark *k = &s->ex.marks[i];

        if ((k->m.flags & NET_MARK_SHARED) && memcmp(k->owner, c->hello.id, NET_ID_BYTES)) {
            send_mark(c, k, false, false);
            told++;
        }
    }
}

static void marks_line(Server *s, char *line)
{
    char idt[40], *tab;
    uint8_t id[NET_ID_BYTES];
    int index, flags, color, dim, at = -1;
    long long x, z;
    SrvMark *k;

    if (sscanf(line, "M %39s %d %d %d %d %lld %lld %n", idt, &index, &flags, &color, &dim, &x, &z, &at) != 7 ||
        at <= 0 || (tab = strchr(line + at, '\t')) == NULL || tab == line + at || !tab[1] ||
        strlen(idt) != 2 * NET_ID_BYTES || !srv_unhex(idt, id) || index < 0 || index >= NET_MARK_MAX ||
        flags < 1 || flags > (NET_MARK_LIVE | NET_MARK_SHARED) || !(flags & NET_MARK_LIVE) || color < 0 ||
        color >= NET_MARK_COLORS || (dim != UNDER_OVER && dim != UNDER_BELOW) || x <= -MARK_FAR || x >= MARK_FAR ||
        z <= -MARK_FAR || z >= MARK_FAR || mark_index(s, id, index) >= 0 || s->ex.marks_n >= SRV_MARKS_MAX)
        return;
    *tab = '\0';
    k = &s->ex.marks[s->ex.marks_n++];
    memset(k, 0, sizeof *k);
    memcpy(k->owner, id, NET_ID_BYTES);
    snprintf(k->who, sizeof k->who, "%s", tab + 1);
    k->m.index = (uint8_t)index;
    k->m.flags = (uint8_t)flags;
    k->m.color = (uint8_t)color;
    k->m.dim = (uint8_t)dim;
    k->m.x = (int32_t)x;
    k->m.z = (int32_t)z;
    snprintf(k->m.name, sizeof k->m.name, "%s", line + at);
}

void srv_marks_read(Server *s)
{
    char path[260], *text, *line;
    long n;

    s->ex.marks_n = 0;
    s->ex.marks_dirty = false;
    snprintf(path, sizeof path, "%s/marks.txt", s->cfg.dir);
    if ((text = srv_read_file(path, &n)) == NULL)
        return; /* none yet: a world from before UI-1 */
    for (line = strtok(text, "\r\n"); line; line = strtok(NULL, "\r\n"))
        marks_line(s, line);
    free(text);
}

bool srv_marks_save(Server *s)
{
    char path[260], *text;
    int i, n = 0;
    bool ok;

    if (!s->ex.marks_dirty)
        return true;
    if ((text = malloc((size_t)SRV_MARKS_MAX * MARK_LINE + 1)) == NULL)
        return false;
    for (i = 0; i < s->ex.marks_n; i++) {
        const SrvMark *k = &s->ex.marks[i];
        char idt[2 * NET_ID_BYTES + 1];

        srv_hex(k->owner, idt);
        n += snprintf(text + n, MARK_LINE, "M %s %d %d %d %d %ld %ld %s\t%s\n", idt, k->m.index, k->m.flags,
                      k->m.color, k->m.dim, (long)k->m.x, (long)k->m.z, k->m.name, k->who[0] ? k->who : "-");
    }
    snprintf(path, sizeof path, "%s/marks.txt", s->cfg.dir);
    ok = srv_write_file(path, text, n);
    free(text);
    if (ok)
        s->ex.marks_dirty = false;
    return ok;
}
