#include "save.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "block.h"
#include "keymap.h"
#include "sky.h"
#include "save_internal.h"
#include "stream.h"

/* The packing half of save.h: bytes in, bytes out, no files (those are in
 * save_files.c). world.dat's packing is in save_info.c. */

#define VERSION 1u      /* every file but world.dat */
#define SET_CAP_MAX (1 << 24) /* the chunk set's most places: 8 million saved chunks */

/* --- Packing --- */

uint32_t save_crc32(const void *data, size_t n)
{
    const uint8_t *p = data;
    uint32_t crc = 0xFFFFFFFFu;
    size_t i;
    int k;

    for (i = 0; i < n; i++) {
        crc ^= p[i];
        for (k = 0; k < 8; k++)
            crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
    }
    return ~crc;
}

static void seal(uint8_t *p, size_t size, const char *mark)
{
    seal_as(p, size, mark, VERSION);
}

static bool sealed(const uint8_t *p, size_t size, const char *mark)
{
    return sealed_as(p, size, mark, VERSION);
}

size_t save_rle_pack(const Chunk *c, uint8_t *out)
{
    const uint8_t *b = &c->blocks[0][0][0];
    size_t i = 0, n = 0;

    while (i < SAVE_CHUNK_BLOCKS) {
        size_t run = 1;

        while (i + run < SAVE_CHUNK_BLOCKS && run < 255 && b[i + run] == b[i])
            run++;
        out[n++] = (uint8_t)run;
        out[n++] = b[i];
        i += run;
    }
    return n;
}

bool save_rle_unpack(const uint8_t *in, size_t n, Chunk *c)
{
    uint8_t *b = &c->blocks[0][0][0];
    size_t i = 0, k;

    if (n % 2)
        return false;
    for (k = 0; k < n; k += 2) {
        size_t run = in[k];

        if (run == 0 || !block_id_ok(in[k + 1]) || run > SAVE_CHUNK_BLOCKS - i) /* overnight 11-30: ids */
            return false;
        memset(b + i, in[k + 1], run);
        i += run;
    }
    return i == SAVE_CHUNK_BLOCKS;
}

#define SETTINGS_VERSION 4u /* row 7-08; 3 (row 7-03) had no camera, 2 no buttons, 1 only view and last */

void save_settings_pack(const SaveSettings *s, uint8_t out[SAVE_SETTINGS_SIZE])
{
    out[8] = (uint8_t)s->view;
    put32(out + 9, (uint32_t)s->last);
    out[13] = (uint8_t)s->music;
    out[14] = (uint8_t)s->sound;
    out[15] = (uint8_t)s->look;
    out[16] = (uint8_t)((s->fps ? 1 : 0) | (s->invert ? 2 : 0));
    memcpy(out + 17, s->keys, SAVE_KEY_ACTIONS);
    out[17 + SAVE_KEY_ACTIONS] = (uint8_t)s->camera;
    seal_as(out, SAVE_SETTINGS_SIZE, "BS2S", SETTINGS_VERSION);
}

bool save_settings_unpack(const uint8_t *in, size_t n, SaveSettings *s)
{
    bool v1 = n == SAVE_SETTINGS_SIZE_V1 && sealed(in, n, "BS2S");
    bool v2 = n == SAVE_SETTINGS_SIZE_V2 && sealed_as(in, n, "BS2S", 2u);
    bool v3 = n == SAVE_SETTINGS_SIZE_V3 && sealed_as(in, n, "BS2S", 3u);
    uint32_t last;
    KeyMap keys;

    if (!v1 && !v2 && !v3 &&
        !(n == SAVE_SETTINGS_SIZE && sealed_as(in, n, "BS2S", SETTINGS_VERSION)))
        return false;
    keymap_default(&keys);
    if (!v1 && !v2) { /* row 7-08: a version 3 file settles the camera's button */
        memcpy(keys.button, in + 17, v3 ? SAVE_KEY_ACTIONS_V3 : SAVE_KEY_ACTIONS);
        if (v3)
            keymap_settle(keys.button, SAVE_KEY_ACTIONS_V3);
        if (!keymap_valid(keys.button))
            return false;
    }
    if (!v1 && !v2 && !v3 && in[17 + SAVE_KEY_ACTIONS] >= SAVE_CAMERA_MODES)
        return false;
    last = get32(in + 9);
    if (in[8] < STREAM_VIEW_MIN || in[8] > STREAM_VIEW_MAX || last > SAVE_WORLDS_MAX)
        return false;
    if (!v1 && (in[13] > SAVE_VOLUME_MAX || in[14] > SAVE_VOLUME_MAX ||
                in[15] < SAVE_LOOK_MIN || in[15] > SAVE_LOOK_MAX || in[16] > 3))
        return false;
    s->view = in[8];
    s->last = (int)last;
    s->music = v1 ? SAVE_VOLUME_MAX : in[13];
    s->sound = v1 ? SAVE_VOLUME_MAX : in[14];
    s->look = v1 ? SAVE_LOOK_DEFAULT : in[15];
    s->fps = v1 || (in[16] & 1) != 0;
    s->invert = !v1 && (in[16] & 2) != 0;
    memcpy(s->keys, keys.button, SAVE_KEY_ACTIONS);
    s->camera = v1 || v2 || v3 ? 0 : in[17 + SAVE_KEY_ACTIONS];
    return true;
}

void save_name_pack(const char *name, uint8_t out[SAVE_NAME_SIZE])
{
    size_t n = strlen(name);

    memset(out + 8, 0, WORLDNAME_MAX);
    memcpy(out + 8, name, n < WORLDNAME_MAX ? n : WORLDNAME_MAX);
    seal(out, SAVE_NAME_SIZE, "BS2N");
}

bool save_name_unpack(const uint8_t in[SAVE_NAME_SIZE], char name[WORLDNAME_SIZE])
{
    char got[WORLDNAME_SIZE];
    size_t n;

    if (!sealed(in, SAVE_NAME_SIZE, "BS2N"))
        return false;
    memcpy(got, in + 8, WORLDNAME_MAX);
    got[WORLDNAME_MAX] = '\0';
    for (n = strlen(got); n < WORLDNAME_MAX; n++)
        if (in[8 + n] != 0)
            return false; /* bytes after the name's end */
    if (!worldname_valid(got))
        return false;
    memcpy(name, got, WORLDNAME_SIZE);
    return true;
}

void save_chunk_name(char *out, int cx, int cz)
{
    sprintf(out, "x%dz%d.chk", cx, cz);
}

/* A whole number as save_chunk_name() writes it, from *p; moves *p past it. */
static bool parse_int(const char **p, int *v)
{
    const char *s = *p;
    bool neg = *s == '-';
    long long n = 0;
    int digits = 0;

    if (neg)
        s++;
    if (*s == '0' && (s[1] >= '0' && s[1] <= '9'))
        return false; /* a leading zero */
    while (*s >= '0' && *s <= '9') {
        n = n * 10 + (*s++ - '0');
        if (++digits > 10)
            return false;
    }
    if (digits == 0 || (neg && n == 0))
        return false;
    if (neg)
        n = -n;
    if (n < -2147483647LL - 1 || n > 2147483647LL)
        return false;
    *v = (int)n;
    *p = s;
    return true;
}

bool save_chunk_name_parse(const char *name, int *cx, int *cz)
{
    const char *p = name;
    int x, z;

    if (*p++ != 'x' || !parse_int(&p, &x) || *p++ != 'z' || !parse_int(&p, &z))
        return false;
    if (strcmp(p, ".chk") != 0 && strcmp(p, ".chk.tmp") != 0)
        return false;
    *cx = x;
    *cz = z;
    return true;
}

/* --- Chunk sets --- */

void save_set_init(SaveChunkSet *s)
{
    s->xz = NULL;
    s->used = NULL;
    s->count = 0;
    s->cap = 0;
}

static uint32_t hash_xz(int cx, int cz)
{
    uint32_t h = (uint32_t)cx * 0x9E3779B1u ^ (uint32_t)cz * 0x85EBCA77u;

    h ^= h >> 15;
    h *= 0x2C1B3C6Du;
    return h ^ (h >> 12);
}

/* The index where (cx, cz) is, or the free one where it would go. */
static int find(const SaveChunkSet *s, int cx, int cz)
{
    int i = (int)(hash_xz(cx, cz) & (uint32_t)(s->cap - 1));

    while (s->used[i] && (s->xz[2 * i] != cx || s->xz[2 * i + 1] != cz))
        i = (i + 1) & (s->cap - 1);
    return i;
}

static bool grow(SaveChunkSet *s)
{
    SaveChunkSet bigger;
    int i;

    if (s->cap < 0 || s->cap >= SET_CAP_MAX)
        return false;
    bigger.cap = s->cap ? s->cap * 2 : 64;
    bigger.count = 0;
    bigger.xz = malloc((size_t)bigger.cap * 2 * sizeof(int32_t));
    bigger.used = calloc((size_t)bigger.cap, 1);
    if (!bigger.xz || !bigger.used) {
        free(bigger.xz);
        free(bigger.used);
        return false;
    }
    for (i = 0; i < s->cap; i++)
        if (s->used[i]) {
            int k = find(&bigger, s->xz[2 * i], s->xz[2 * i + 1]);

            bigger.used[k] = 1;
            bigger.xz[2 * k] = s->xz[2 * i];
            bigger.xz[2 * k + 1] = s->xz[2 * i + 1];
            bigger.count++;
        }
    save_set_free(s);
    *s = bigger;
    return true;
}

bool save_set_add(SaveChunkSet *s, int cx, int cz)
{
    int k;

    if (save_set_has(s, cx, cz))
        return true;
    if ((s->count + 1) * 2 > s->cap && !grow(s))
        return false;
    k = find(s, cx, cz);
    s->used[k] = 1;
    s->xz[2 * k] = cx;
    s->xz[2 * k + 1] = cz;
    s->count++;
    return true;
}

bool save_set_has(const SaveChunkSet *s, int cx, int cz)
{
    return s->cap > 0 && s->used[find(s, cx, cz)];
}

void save_set_free(SaveChunkSet *s)
{
    free(s->xz);
    free(s->used);
    save_set_init(s);
}

/* --- Chunk files --- */

size_t save_chunk_pack(const Chunk *c, int cx, int cz, uint8_t *out)
{
    size_t len = save_rle_pack(c, out + SAVE_CHUNK_HEAD);
    size_t size = SAVE_CHUNK_HEAD + len + 4;

    put32(out + 8, (uint32_t)cx);
    put32(out + 12, (uint32_t)cz);
    put32(out + 16, (uint32_t)len);
    seal(out, size, "BS2C");
    return size;
}

bool save_chunk_unpack(const uint8_t *buf, long n, int cx, int cz, Chunk *c)
{
    uint32_t len;

    if (n < SAVE_CHUNK_HEAD + 4)
        return false;
    len = get32(buf + 16);
    return len <= SAVE_RLE_MAX && (long)len == n - SAVE_CHUNK_HEAD - 4 &&
           sealed(buf, (size_t)n, "BS2C") && (int32_t)get32(buf + 8) == cx &&
           (int32_t)get32(buf + 12) == cz && save_rle_unpack(buf + SAVE_CHUNK_HEAD, len, c);
}

/* --- Autosave --- */

bool save_due(uint64_t now_ms, uint64_t last_ms)
{
    return now_ms >= last_ms && now_ms - last_ms >= SAVE_AUTOSAVE_MS;
}
