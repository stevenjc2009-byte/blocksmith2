#include "srv.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "under.h"
#include "world_coords.h"

/* MP-5: land claimed a chunk at a time, and who else may build on it
 * (srv_more.h), kept in claims.txt in the world folder:
 *   "C <owner id> <world> <cx> <cz> <owner name>"
 *   "T <owner id> <guest id> <guest name>"
 * Only the owner, a player they trust or an admin may change a claimed
 * chunk's cells, open its chests and furnaces or write on its signs. */

#define CLAIM_LINE 80 /* a line of claims.txt, at most */

static void reply(SrvConn *c, const char *fmt, ...)
{
    char text[NET_CHAT_MAX + 1];
    va_list ap;

    va_start(ap, fmt);
    vsnprintf(text, sizeof text, fmt, ap);
    va_end(ap);
    srv_chat_to(c, text);
}

static bool same(const uint8_t a[NET_ID_BYTES], const uint8_t b[NET_ID_BYTES])
{
    return !memcmp(a, b, NET_ID_BYTES);
}

static void name_copy(char out[NET_NAME_MAX + 1], const char *name)
{
    size_t n = strlen(name);

    if (n > NET_NAME_MAX)
        n = NET_NAME_MAX;
    memcpy(out, name, n);
    out[n] = 0;
}

static int claim_index(const Server *s, int dim, int32_t cx, int32_t cz)
{
    int i;

    for (i = 0; i < s->ex.claims_n; i++)
        if (s->ex.claims[i].dim == dim && s->ex.claims[i].cx == cx && s->ex.claims[i].cz == cz)
            return i;
    return -1;
}

const SrvClaim *srv_claim_at(const Server *s, int dim, int x, int z)
{
    int i = claim_index(s, dim, block_to_chunk(x), block_to_chunk(z));

    return i >= 0 ? &s->ex.claims[i] : NULL;
}

static int trust_index(const Server *s, const uint8_t owner[NET_ID_BYTES], const uint8_t guest[NET_ID_BYTES])
{
    int i;

    for (i = 0; i < s->ex.trust_n; i++)
        if (same(s->ex.trust[i].owner, owner) && same(s->ex.trust[i].guest, guest))
            return i;
    return -1;
}

bool srv_claim_may(Server *s, SrvConn *c, int x, int z)
{
    const SrvClaim *cl = srv_claim_at(s, c->dim, x, z);

    if (!cl || same(cl->owner, c->hello.id) || srv_is_op(s, c->hello.id) || trust_index(s, cl->owner, c->hello.id) >= 0)
        return true;
    if (s->now - c->ex.claim_told >= SRV_CLAIM_TOLD || c->ex.claim_told <= 0.0) {
        reply(c, "THIS LAND IS %s'S", cl->name);
        c->ex.claim_told = s->now;
    }
    return false;
}

static SrvConn *by_name(Server *s, const char *name)
{
    int i;

    for (i = 0; i < NET_SLOTS; i++)
        if (s->player[i] && name[0] && !strcmp(s->player[i]->name, name))
            return s->player[i];
    return NULL;
}

static void claim(Server *s, SrvConn *c)
{
    int32_t cx = block_to_chunk((int)floorf(c->x)), cz = block_to_chunk((int)floorf(c->z));
    int i = claim_index(s, c->dim, cx, cz), mine = 0;
    SrvClaim *cl;

    if (c->dead || c->crossing) {
        reply(c, c->dead ? "NOT WHILE DEAD" : "NOT NOW");
        return;
    }
    if (i >= 0) {
        if (same(s->ex.claims[i].owner, c->hello.id))
            reply(c, "THIS LAND IS YOURS ALREADY");
        else
            reply(c, "THIS LAND IS %s'S", s->ex.claims[i].name);
        return;
    }
    for (i = 0; i < s->ex.claims_n; i++)
        mine += same(s->ex.claims[i].owner, c->hello.id);
    if (mine >= SRV_CLAIMS_EACH && !srv_is_op(s, c->hello.id)) {
        reply(c, "YOU HAVE %d CLAIMS: !UNCLAIM ONE FIRST", mine);
        return;
    }
    if (s->ex.claims_n >= SRV_CLAIMS_MAX) {
        reply(c, "NO ROOM FOR MORE CLAIMS");
        return;
    }
    cl = &s->ex.claims[s->ex.claims_n++];
    memset(cl, 0, sizeof *cl);
    memcpy(cl->owner, c->hello.id, NET_ID_BYTES);
    name_copy(cl->name, c->name);
    cl->dim = (uint8_t)c->dim;
    cl->cx = cx;
    cl->cz = cz;
    s->ex.claims_dirty = true;
    reply(c, "CLAIMED X %d TO %d, Z %d TO %d", cx * CHUNK_SIZE, cx * CHUNK_SIZE + CHUNK_SIZE - 1, cz * CHUNK_SIZE,
          cz * CHUNK_SIZE + CHUNK_SIZE - 1);
}

static void unclaim(Server *s, SrvConn *c)
{
    int i = claim_index(s, c->dim, block_to_chunk((int)floorf(c->x)), block_to_chunk((int)floorf(c->z)));

    if (i < 0) {
        reply(c, "NO ONE'S LAND");
        return;
    }
    if (!same(s->ex.claims[i].owner, c->hello.id) && !srv_is_op(s, c->hello.id)) {
        reply(c, "THIS LAND IS %s'S", s->ex.claims[i].name);
        return;
    }
    s->ex.claims_n--;
    memmove(&s->ex.claims[i], &s->ex.claims[i + 1], (size_t)(s->ex.claims_n - i) * sizeof s->ex.claims[0]);
    s->ex.claims_dirty = true;
    reply(c, "UNCLAIMED");
}

static void land(Server *s, SrvConn *c)
{
    const SrvClaim *cl = srv_claim_at(s, c->dim, (int)floorf(c->x), (int)floorf(c->z));

    if (!cl)
        reply(c, "NO ONE'S LAND: !CLAIM IT");
    else if (same(cl->owner, c->hello.id))
        reply(c, "YOUR LAND");
    else
        reply(c, "THIS LAND IS %s'S%s", cl->name, trust_index(s, cl->owner, c->hello.id) >= 0 ? ": YOU MAY BUILD" : "");
}

static void trust(Server *s, SrvConn *c, const char *name, bool on)
{
    SrvConn *g = by_name(s, name);
    int i;

    if (!name[0]) {
        reply(c, on ? "!TRUST NAME" : "!UNTRUST NAME");
        return;
    }
    for (i = 0; i < s->ex.trust_n; i++) /* by name: they may be away */
        if (same(s->ex.trust[i].owner, c->hello.id) && !strcmp(s->ex.trust[i].name, name))
            break;
    if (!on) {
        if (i == s->ex.trust_n) {
            reply(c, "%s IS NOT TRUSTED", name);
            return;
        }
        s->ex.trust_n--;
        memmove(&s->ex.trust[i], &s->ex.trust[i + 1], (size_t)(s->ex.trust_n - i) * sizeof s->ex.trust[0]);
        s->ex.claims_dirty = true;
        reply(c, "%s MAY NO LONGER BUILD ON YOUR LAND", name);
        return;
    }
    if (!g) {
        reply(c, "NO PLAYER %s", name);
        return;
    }
    if (g == c) {
        reply(c, "NOT YOURSELF");
        return;
    }
    if (trust_index(s, c->hello.id, g->hello.id) >= 0) {
        reply(c, "%s IS TRUSTED ALREADY", name);
        return;
    }
    if (s->ex.trust_n >= SRV_TRUST_MAX) {
        reply(c, "NO ROOM FOR MORE");
        return;
    }
    memcpy(s->ex.trust[s->ex.trust_n].owner, c->hello.id, NET_ID_BYTES);
    memcpy(s->ex.trust[s->ex.trust_n].guest, g->hello.id, NET_ID_BYTES);
    name_copy(s->ex.trust[s->ex.trust_n].name, g->name);
    s->ex.trust_n++;
    s->ex.claims_dirty = true;
    reply(c, "%s MAY BUILD ON YOUR LAND", name);
    reply(g, "%s LETS YOU BUILD ON THEIR LAND", c->name);
}

bool srv_claim_cmd(Server *s, SrvConn *c, const char *cmd, const char *arg)
{
    if (!strcmp(cmd, "CLAIM"))
        claim(s, c);
    else if (!strcmp(cmd, "UNCLAIM"))
        unclaim(s, c);
    else if (!strcmp(cmd, "LAND"))
        land(s, c);
    else if (!strcmp(cmd, "TRUST") || !strcmp(cmd, "UNTRUST"))
        trust(s, c, arg, cmd[0] == 'T');
    else
        return false;
    return true;
}

static void claims_line(Server *s, char *line)
{
    char kind[4], a[40], b[40];
    const char *name;
    uint8_t ida[NET_ID_BYTES], idb[NET_ID_BYTES];
    int dim, at = -1;
    long long cx, cz;

    if (sscanf(line, "%3s", kind) != 1)
        return;
    if (!strcmp(kind, "C") && sscanf(line, "%*s %39s %d %lld %lld %n", a, &dim, &cx, &cz, &at) == 4 && at > 0 &&
        (name = line + at)[0] &&
        strlen(a) == 2 * NET_ID_BYTES && srv_unhex(a, ida) && (dim == UNDER_OVER || dim == UNDER_BELOW) &&
        cx > -(1LL << 26) && cx < (1LL << 26) && cz > -(1LL << 26) && cz < (1LL << 26) &&
        claim_index(s, dim, (int32_t)cx, (int32_t)cz) < 0 && s->ex.claims_n < SRV_CLAIMS_MAX) {
        SrvClaim *cl = &s->ex.claims[s->ex.claims_n++];

        memcpy(cl->owner, ida, NET_ID_BYTES);
        name_copy(cl->name, name);
        cl->dim = (uint8_t)dim;
        cl->cx = (int32_t)cx;
        cl->cz = (int32_t)cz;
    } else if (!strcmp(kind, "T") && sscanf(line, "%*s %39s %39s %n", a, b, &at) == 2 && at > 0 &&
               (name = line + at)[0] &&
               strlen(a) == 2 * NET_ID_BYTES && strlen(b) == 2 * NET_ID_BYTES && srv_unhex(a, ida) &&
               srv_unhex(b, idb) && trust_index(s, ida, idb) < 0 && s->ex.trust_n < SRV_TRUST_MAX) {
        memcpy(s->ex.trust[s->ex.trust_n].owner, ida, NET_ID_BYTES);
        memcpy(s->ex.trust[s->ex.trust_n].guest, idb, NET_ID_BYTES);
        name_copy(s->ex.trust[s->ex.trust_n].name, name);
        s->ex.trust_n++;
    }
}

void srv_claims_read(Server *s)
{
    char path[260], *text, *line;
    long n;

    s->ex.claims_n = s->ex.trust_n = 0;
    s->ex.claims_dirty = false;
    snprintf(path, sizeof path, "%s/claims.txt", s->cfg.dir);
    if ((text = srv_read_file(path, &n)) == NULL)
        return; /* none yet: a world from before MP-5 */
    for (line = strtok(text, "\r\n"); line; line = strtok(NULL, "\r\n"))
        claims_line(s, line);
    free(text);
}

bool srv_claims_save(Server *s)
{
    char path[260], *text;
    int i, n = 0;
    bool ok;

    if (!s->ex.claims_dirty)
        return true;
    if ((text = malloc((size_t)(SRV_CLAIMS_MAX + SRV_TRUST_MAX) * CLAIM_LINE + 1)) == NULL)
        return false;
    for (i = 0; i < s->ex.claims_n; i++) {
        const SrvClaim *cl = &s->ex.claims[i];
        char idt[2 * NET_ID_BYTES + 1];

        srv_hex(cl->owner, idt);
        n += snprintf(text + n, CLAIM_LINE, "C %s %d %ld %ld %s\n", idt, cl->dim, (long)cl->cx, (long)cl->cz,
                      cl->name[0] ? cl->name : "-");
    }
    for (i = 0; i < s->ex.trust_n; i++) {
        char a[2 * NET_ID_BYTES + 1], b[2 * NET_ID_BYTES + 1];

        srv_hex(s->ex.trust[i].owner, a);
        srv_hex(s->ex.trust[i].guest, b);
        n += snprintf(text + n, CLAIM_LINE, "T %s %s %s\n", a, b, s->ex.trust[i].name[0] ? s->ex.trust[i].name : "-");
    }
    snprintf(path, sizeof path, "%s/claims.txt", s->cfg.dir);
    ok = srv_write_file(path, text, n);
    free(text);
    if (ok)
        s->ex.claims_dirty = false;
    return ok;
}
