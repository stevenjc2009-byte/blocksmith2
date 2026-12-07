#define _POSIX_C_SOURCE 200809L
#include "srv.h"

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <direct.h>
#include <windows.h>
#else
#include <sys/stat.h>
#endif

#include "invite.h"
#include "net_buf.h"
#include "save.h"
#include "save_boxes.h"
#include "save_creatures.h"
#include "save_signs.h"

/* mp-: the server's files (srv.h): server.cfg, bans.txt, players.dat
 * and world.dat. Every write goes to a .tmp first and is renamed over the
 * old file, so a crash mid-write leaves the old one whole. */

#define PLAYERS_MAGIC 0x50325342u /* "BS2P" */
#define WORLD_MAGIC 0x57325342u   /* "BS2W" */

bool srv_mkdir(const char *path)
{
#ifdef _WIN32
    if (_mkdir(path) == 0 || errno == EEXIST)
        return true;
#else
    if (mkdir(path, 0755) == 0 || errno == EEXIST)
        return true;
#endif
    return false;
}

bool srv_write_file(const char *path, const void *data, long n)
{
    char tmp[320];
    FILE *f;
    bool ok;

    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    f = fopen(tmp, "wb");
    if (!f)
        return false;
    ok = fwrite(data, 1, (size_t)n, f) == (size_t)n;
    ok = fflush(f) == 0 && ok;
    ok = fclose(f) == 0 && ok;
#ifdef _WIN32
    ok = ok && MoveFileExA(tmp, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
#else
    ok = ok && rename(tmp, path) == 0;
#endif
    if (!ok)
        remove(tmp);
    return ok;
}

void *srv_read_file(const char *path, long *n)
{
    FILE *f = fopen(path, "rb");
    uint8_t *buf = NULL;
    long size;

    *n = 0;
    if (!f)
        return NULL;
    if (fseek(f, 0, SEEK_END) == 0 && (size = ftell(f)) >= 0 && size < (64L << 20) && fseek(f, 0, SEEK_SET) == 0) {
        buf = malloc((size_t)size + 1);
        if (buf && fread(buf, 1, (size_t)size, f) != (size_t)size) {
            free(buf);
            buf = NULL;
        }
        if (buf) {
            buf[size] = 0;
            *n = size;
        }
    }
    fclose(f);
    return buf;
}

void srv_config_default(SrvConfig *cfg)
{
    memset(cfg, 0, sizeof *cfg);
    cfg->port = NET_PORT;
    gamerules_new(&cfg->rules);
    cfg->max_players = 8;
    cfg->view = 6;
    cfg->sleep = 50; /* MP-3 */
    cfg->diff = MECH_NORMAL;
    snprintf(cfg->motd, sizeof cfg->motd, "WELCOME");
    snprintf(cfg->dir, sizeof cfg->dir, "world");
}

static int clamp(int v, int lo, int hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}

bool srv_config_read(SrvConfig *cfg, const char *path)
{
    long n;
    char *text = srv_read_file(path, &n), *line;

    if (!text)
        return false;
    for (line = strtok(text, "\r\n"); line; line = strtok(NULL, "\r\n")) {
        char key[32], value[NET_MOTD_MAX + 1];

        while (isspace((unsigned char)*line))
            line++;
        if (*line == '#' || sscanf(line, "%31[a-z_] = %32[^\n]", key, value) != 2)
            continue;
        if (!strcmp(key, "port"))
            cfg->port = clamp(atoi(value), 1, 65534);
        else if (!strcmp(key, "seed"))
            cfg->seed = (uint32_t)strtoul(value, NULL, 10), cfg->seed_set = true;
        else if (!strcmp(key, "mode"))
            cfg->rules.mode = !strcmp(value, "creative") ? GAMEMODE_CREATIVE : GAMEMODE_SURVIVAL;
        else if (!strcmp(key, "death"))
            cfg->rules.death = !strcmp(value, "keep") ? DEATH_KEEP_ITEMS
                               : !strcmp(value, "one") ? DEATH_ONE_CHANCE : DEATH_NORMAL;
        else if (!strcmp(key, "difficulty"))
            cfg->diff = (uint8_t)mech_diff_parse(value);
        else if (!strcmp(key, "monsters") || !strcmp(key, "weather") || !strcmp(key, "daycycle"))
            cfg->rules_off = (uint8_t)mech_rule_cfg(cfg->rules_off, key, value);
        else if (!strcmp(key, "max_players"))
            cfg->max_players = clamp(atoi(value), 1, NET_SLOTS);
        else if (!strcmp(key, "view"))
            cfg->view = clamp(atoi(value), 2, 16);
        else if (!strcmp(key, "proxy_protocol"))
            cfg->proxy_protocol = srv_cfg_on(value);
        else if (!strcmp(key, "motd"))
            snprintf(cfg->motd, sizeof cfg->motd, "%s", value);
        else
            srv_config_more(cfg, key, value); /* the v0.4.0 picks' keys (srv_cfg.c) */
    }
    gamerules_settle(&cfg->rules);
    free(text);
    return true;
}

void srv_hex(const uint8_t id[NET_ID_BYTES], char out[2 * NET_ID_BYTES + 1])
{
    int i;

    for (i = 0; i < NET_ID_BYTES; i++)
        snprintf(out + 2 * i, 3, "%02x", id[i]);
}

bool srv_unhex(const char *s, uint8_t id[NET_ID_BYTES])
{
    int i;

    for (i = 0; i < NET_ID_BYTES; i++) {
        unsigned v;

        if (!isxdigit((unsigned char)s[2 * i]) || !isxdigit((unsigned char)s[2 * i + 1]) ||
            sscanf(s + 2 * i, "%2x", &v) != 1)
            return false;
        id[i] = (uint8_t)v;
    }
    return true;
}

/* bans.txt: a line a ban, "<id in hex> <a.b.c.d> <name>". */
bool srv_bans_read(Server *s)
{
    char path[260];
    long n;
    char *text, *line;

    s->bans_n = 0;
    snprintf(path, sizeof path, "%s/bans.txt", s->cfg.dir);
    text = srv_read_file(path, &n);
    if (!text)
        return false;
    for (line = strtok(text, "\r\n"); line && s->bans_n < SRV_BANS_MAX; line = strtok(NULL, "\r\n")) {
        SrvBan *b = &s->bans[s->bans_n];
        char idt[40], ipt[40], name[40] = "";
        int port;

        memset(b, 0, sizeof *b);
        if (sscanf(line, "%39s %39s %39s", idt, ipt, name) < 2 || strlen(idt) != 2 * NET_ID_BYTES ||
            !srv_unhex(idt, b->id) || !invite_parse(ipt, &b->ip, &port))
            continue;
        name[NET_NAME_MAX] = 0;
        memcpy(b->name, name, sizeof b->name - 1); /* name[] is longer and cut */
        s->bans_n++;
    }
    free(text);
    return true;
}

bool srv_bans_write(const Server *s)
{
    char path[260], *text = malloc((size_t)SRV_BANS_MAX * 64 + 1);
    int i, n = 0;
    bool ok;

    if (!text)
        return false;
    text[0] = 0;
    for (i = 0; i < s->bans_n; i++) {
        char idt[2 * NET_ID_BYTES + 1], ipt[INVITE_ADDR_TEXT];

        srv_hex(s->bans[i].id, idt);
        invite_addr_text(s->bans[i].ip, 0, ipt);
        n += snprintf(text + n, 64, "%s %s %s\n", idt, ipt, s->bans[i].name[0] ? s->bans[i].name : "-");
    }
    snprintf(path, sizeof path, "%s/bans.txt", s->cfg.dir);
    ok = srv_write_file(path, text, n);
    free(text);
    return ok;
}

bool srv_banned(const Server *s, const uint8_t id[NET_ID_BYTES], uint32_t ip)
{
    static const uint8_t none[NET_ID_BYTES];
    int i;

    for (i = 0; i < s->bans_n; i++)
        if ((s->bans[i].ip != 0 && !srv_loopback(ip) && s->bans[i].ip == ip) ||
            (id && memcmp(s->bans[i].id, none, NET_ID_BYTES) && !memcmp(s->bans[i].id, id, NET_ID_BYTES)))
            return true;
    return false;
}

SrvSeen *srv_seen(Server *s, const uint8_t id[NET_ID_BYTES], bool make)
{
    int i;

    for (i = 0; i < s->seen_n; i++)
        if (!memcmp(s->seen[i].id, id, NET_ID_BYTES))
            return &s->seen[i];
    if (!make)
        return NULL;
    if (s->seen_n == s->seen_cap) {
        int cap = s->seen_cap ? s->seen_cap * 2 : 16;
        SrvSeen *g = realloc(s->seen, (size_t)cap * sizeof *g);

        if (!g)
            return NULL;
        s->seen = g;
        s->seen_cap = cap;
    }
    memset(&s->seen[s->seen_n], 0, sizeof s->seen[0]);
    memcpy(s->seen[s->seen_n].id, id, NET_ID_BYTES);
    return &s->seen[s->seen_n++];
}

/* A blob with its length before it. */
static void blob(NetW *w, const uint8_t *p, size_t n)
{
    netw_u32(w, (uint32_t)n);
    netw_bytes(w, p, (int)n);
}

/* world.dat: the seed, time, weather, boxes, signs and creatures, then the
 * players (where each was and what it held). */
bool srv_world_write(Server *s)
{
    SrvDim *d = &s->dim[UNDER_OVER]; /* und-: the one below's are in under/world.dat */
    size_t nb = save_boxes_size(&d->world.boxes), ns = save_signs_size(&d->world.signs),
           nc = save_creatures_size(&d->cs);
    long cap = 64 + (long)(nb + ns + nc) + (long)s->seen_n * (NET_ID_BYTES + NET_NAME_MAX + 20 + 4 * NET_INV_SLOTS);
    uint8_t *buf = malloc((size_t)cap), *tmp = malloc(nb + ns + nc + 1);
    char path[260];
    NetW w;
    int i, j;
    bool ok;

    if (!buf || !tmp) {
        free(buf);
        free(tmp);
        return false;
    }
    netw_init(&w, buf, (int)cap);
    netw_u32(&w, WORLD_MAGIC);
    netw_u32(&w, d->world.seed);
    netw_u32(&w, (uint32_t)(s->daytime * 65536.0f));
    netw_u8(&w, s->weather.raining);
    netw_u32(&w, (uint32_t)(s->weather.left * 16.0f));
    netw_u8(&w, (unsigned)(s->weather.strength * 255.0f + 0.5f));
    blob(&w, tmp, save_boxes_pack(&d->world.boxes, tmp));
    blob(&w, tmp, save_signs_pack(&d->world.signs, tmp));
    blob(&w, tmp, save_creatures_pack(&d->cs, tmp));
    netw_u32(&w, (uint32_t)s->seen_n);
    for (i = 0; i < s->seen_n; i++) {
        const SrvSeen *p = &s->seen[i];

        netw_bytes(&w, p->id, NET_ID_BYTES);
        netw_str(&w, p->name, NET_NAME_MAX);
        netw_i32(&w, net_fix(p->x));
        netw_i32(&w, net_fix(p->y));
        netw_i32(&w, net_fix(p->z));
        netw_u8(&w, p->yaw);
        for (j = 0; j < NET_INV_SLOTS; j++) {
            netw_u16(&w, p->inv[j].id);
            netw_u16(&w, p->inv[j].count);
        }
    }
    netw_u32(&w, save_crc32(buf, (size_t)w.n));
    snprintf(path, sizeof path, "%s/world.dat", s->cfg.dir);
    ok = !w.err && srv_write_file(path, buf, w.n);
    free(buf);
    free(tmp);
    return ok;
}

static const uint8_t *get_blob(NetR *r, long *n)
{
    uint32_t len = netr_u32(r);
    const uint8_t *p = r->p + r->pos;

    if (r->err || len > (uint32_t)(r->n - r->pos)) {
        r->err = true;
        *n = 0;
        return NULL;
    }
    r->pos += (int)len;
    *n = (long)len;
    return p;
}

/* False if there is no world.dat (a new world); a damaged one is told
 * and left alone (the server will not start over it). */
bool srv_world_read(Server *s)
{
    char path[260];
    long n, bn, sn, cn;
    uint8_t *data;
    const uint8_t *bp, *sp, *cp;
    NetR r;
    uint32_t seen, i;

    snprintf(path, sizeof path, "%s/world.dat", s->cfg.dir);
    data = srv_read_file(path, &n);
    if (!data)
        return false;
    netr_init(&r, data, n >= 4 ? (int)(n - 4) : 0);
    if (n < 8 || save_crc32(data, (size_t)(n - 4)) !=
                     (uint32_t)(data[n - 4] | data[n - 3] << 8 | data[n - 2] << 16 | (uint32_t)data[n - 1] << 24) ||
        netr_u32(&r) != WORLD_MAGIC) {
        free(data);
        return false;
    }
    s->cfg.seed = netr_u32(&r);
    s->daytime = (float)netr_u32(&r) / 65536.0f;
    s->weather.raining = netr_u8(&r) != 0;
    s->weather.left = (float)netr_u32(&r) / 16.0f;
    s->weather.strength = (float)netr_u8(&r) / 255.0f;
    bp = get_blob(&r, &bn);
    sp = get_blob(&r, &sn);
    cp = get_blob(&r, &cn);
    if (bp && save_boxes_ok(bp, bn))
        save_boxes_unpack(bp, bn, &s->dim[UNDER_OVER].world.boxes);
    if (sp && save_signs_ok(sp, sn))
        save_signs_unpack(sp, sn, &s->dim[UNDER_OVER].world.signs);
    if (cp && save_creatures_ok(cp, cn))
        save_creatures_unpack(cp, cn, &s->dim[UNDER_OVER].cs);
    seen = netr_u32(&r);
    for (i = 0; i < seen && !r.err; i++) {
        uint8_t id[NET_ID_BYTES];
        char name[NET_NAME_MAX + 1];
        SrvSeen *p;
        int j;

        netr_bytes(&r, id, NET_ID_BYTES);
        netr_str(&r, name, NET_NAME_MAX);
        p = r.err ? NULL : srv_seen(s, id, true);
        if (!p)
            break;
        snprintf(p->name, sizeof p->name, "%s", name);
        p->x = net_unfix(netr_i32(&r));
        p->y = net_unfix(netr_i32(&r));
        p->z = net_unfix(netr_i32(&r));
        p->yaw = (uint8_t)netr_u8(&r);
        for (j = 0; j < NET_INV_SLOTS; j++) {
            p->inv[j].id = (uint16_t)netr_u16(&r);
            p->inv[j].count = (uint16_t)netr_u16(&r);
            if (!net_slot_ok(&p->inv[j]))
                p->inv[j].id = p->inv[j].count = 0;
        }
    }
    free(data);
    return true;
}
