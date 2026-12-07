#include "srv.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "under.h"

/* MP-2: who is an admin (ops.txt) and the players' homes (homes.txt), in
 * the world folder, by the id a 3DS says hello with (srv_more.h). */

#define LINE_MAX_TEXT 80 /* a line of either file, at most */

static void path_of(const Server *s, const char *file, char *path, size_t cap)
{
    snprintf(path, cap, "%s/%s", s->cfg.dir, file);
}

static int op_at(const Server *s, const uint8_t id[NET_ID_BYTES])
{
    int i;

    for (i = 0; i < s->ex.ops_n; i++)
        if (!memcmp(s->ex.ops[i], id, NET_ID_BYTES))
            return i;
    return -1;
}

bool srv_is_op(const Server *s, const uint8_t id[NET_ID_BYTES])
{
    return op_at(s, id) >= 0;
}

SrvHome *srv_home(Server *s, const uint8_t id[NET_ID_BYTES], bool make)
{
    int i;

    for (i = 0; i < s->ex.homes_n; i++)
        if (!memcmp(s->ex.homes[i].id, id, NET_ID_BYTES))
            return &s->ex.homes[i];
    if (!make || s->ex.homes_n >= SRV_HOMES_MAX)
        return NULL;
    memset(&s->ex.homes[i], 0, sizeof s->ex.homes[i]);
    memcpy(s->ex.homes[i].id, id, NET_ID_BYTES);
    s->ex.homes_n++;
    return &s->ex.homes[i];
}

/* ops.txt: "<id in hex> <name>" a line (the name only for whoever reads it). */
static void ops_read(Server *s)
{
    char path[260], *text, *line;
    long n;

    s->ex.ops_n = 0;
    path_of(s, "ops.txt", path, sizeof path);
    if ((text = srv_read_file(path, &n)) == NULL)
        return;
    for (line = strtok(text, "\r\n"); line && s->ex.ops_n < SRV_OPS_MAX; line = strtok(NULL, "\r\n")) {
        char idt[40], name[40] = "";
        uint8_t id[NET_ID_BYTES];

        if (sscanf(line, "%39s %39s", idt, name) < 1 || strlen(idt) != 2 * NET_ID_BYTES || !srv_unhex(idt, id) ||
            op_at(s, id) >= 0)
            continue;
        memcpy(s->ex.ops[s->ex.ops_n], id, NET_ID_BYTES);
        name[NET_NAME_MAX] = 0;
        memcpy(s->ex.op_name[s->ex.ops_n], name, sizeof s->ex.op_name[0]); /* name[] is longer and cut */
        s->ex.ops_n++;
    }
    free(text);
}

/* homes.txt: "<id in hex> <world> <x> <y> <z>" a line. */
static void homes_read(Server *s)
{
    char path[260], *text, *line;
    long n;

    s->ex.homes_n = 0;
    s->ex.homes_dirty = false;
    path_of(s, "homes.txt", path, sizeof path);
    if ((text = srv_read_file(path, &n)) == NULL)
        return;
    for (line = strtok(text, "\r\n"); line && s->ex.homes_n < SRV_HOMES_MAX; line = strtok(NULL, "\r\n")) {
        char idt[40];
        uint8_t id[NET_ID_BYTES];
        int dim;
        float x, y, z;
        SrvHome *h;

        if (sscanf(line, "%39s %d %f %f %f", idt, &dim, &x, &y, &z) != 5 || strlen(idt) != 2 * NET_ID_BYTES ||
            !srv_unhex(idt, id) || (dim != UNDER_OVER && dim != UNDER_BELOW) || !isfinite(x) || !isfinite(y) ||
            !isfinite(z) || fabsf(x) > 1e7f || fabsf(z) > 1e7f || fabsf(y) > 1e4f ||
            (h = srv_home(s, id, true)) == NULL)
            continue;
        h->dim = (uint8_t)dim;
        h->x = x;
        h->y = y;
        h->z = z;
    }
    free(text);
}

void srv_more_read(Server *s)
{
    ops_read(s);
    homes_read(s);
    srv_claims_read(s); /* MP-5 */
    srv_marks_read(s); /* UI-1 */
}

static bool ops_write(const Server *s)
{
    char path[260], *text = malloc((size_t)SRV_OPS_MAX * LINE_MAX_TEXT + 1);
    int i, n = 0;
    bool ok;

    if (!text)
        return false;
    for (i = 0; i < s->ex.ops_n; i++) {
        char idt[2 * NET_ID_BYTES + 1];

        srv_hex(s->ex.ops[i], idt);
        n += snprintf(text + n, LINE_MAX_TEXT, "%s %s\n", idt, s->ex.op_name[i][0] ? s->ex.op_name[i] : "-");
    }
    path_of(s, "ops.txt", path, sizeof path);
    ok = srv_write_file(path, text, n);
    free(text);
    return ok;
}

bool srv_more_save(Server *s)
{
    char path[260], *text;
    int i, n = 0;
    bool ok;

    if (!s->ex.homes_dirty)
        return true;
    if ((text = malloc((size_t)SRV_HOMES_MAX * LINE_MAX_TEXT + 1)) == NULL)
        return false;
    for (i = 0; i < s->ex.homes_n; i++) {
        const SrvHome *h = &s->ex.homes[i];
        char idt[2 * NET_ID_BYTES + 1];

        srv_hex(h->id, idt);
        n += snprintf(text + n, LINE_MAX_TEXT, "%s %d %.2f %.2f %.2f\n", idt, h->dim, h->x, h->y, h->z);
    }
    path_of(s, "homes.txt", path, sizeof path);
    ok = srv_write_file(path, text, n);
    free(text);
    if (ok)
        s->ex.homes_dirty = false;
    return ok;
}

/* The console's O: O alone lists the admins, O NAME makes the player on
 * now by that name one, or no longer one. */
bool srv_op_admin(Server *s, const char *name, char *out, int cap)
{
    int i, k;

    if (!name[0]) {
        int n = 0;

        snprintf(out, (size_t)cap, "no admins\n");
        for (i = 0; i < s->ex.ops_n && n < cap; i++)
            n += snprintf(out + n, (size_t)(cap - n), "%s\n", s->ex.op_name[i][0] ? s->ex.op_name[i] : "-");
        return true;
    }
    for (i = 0; i < NET_SLOTS; i++)
        if (s->player[i] && !strcmp(s->player[i]->name, name))
            break;
    if (i == NET_SLOTS) {
        snprintf(out, (size_t)cap, "no player %s\n", name);
        return false;
    }
    if ((k = op_at(s, s->player[i]->hello.id)) >= 0) {
        s->ex.ops_n--;
        memmove(s->ex.ops[k], s->ex.ops[k + 1], (size_t)(s->ex.ops_n - k) * sizeof s->ex.ops[0]);
        memmove(s->ex.op_name[k], s->ex.op_name[k + 1], (size_t)(s->ex.ops_n - k) * sizeof s->ex.op_name[0]);
        snprintf(out, (size_t)cap, "%s is no longer an admin\n", name);
    } else if (s->ex.ops_n >= SRV_OPS_MAX) {
        snprintf(out, (size_t)cap, "no room for more admins\n");
        return false;
    } else {
        memcpy(s->ex.ops[s->ex.ops_n], s->player[i]->hello.id, NET_ID_BYTES);
        snprintf(s->ex.op_name[s->ex.ops_n], sizeof s->ex.op_name[0], "%s", name);
        s->ex.ops_n++;
        snprintf(out, (size_t)cap, "%s is an admin\n", name);
    }
    if (!ops_write(s)) {
        snprintf(out, (size_t)cap, "COULD NOT WRITE ops.txt\n");
        return false;
    }
    srv_log(s, "admin %s: %s", name, op_at(s, s->player[i]->hello.id) >= 0 ? "made" : "no longer");
    return true;
}
