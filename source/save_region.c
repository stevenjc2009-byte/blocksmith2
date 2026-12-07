#include "save_region.h"
#include "save_internal.h"
#include "save_io.h"

#include <stdio.h>
#include <string.h>

/* OPT-14: region files (save_region.h). Chunks are copied through one
 * chunk-sized buffer at a time, never a whole region in memory. */

#define REGION_VERSION 1u
#define CHUNK_VERSION 1u /* save.c's VERSION, every chunk file's */

typedef struct {
    uint32_t off[SAVE_REGION_SLOTS], len[SAVE_REGION_SLOTS];
} RegionIndex;

/* One chunk's file, copied from an old region file or a v0.3.1 file. The
 * save code runs one save, copy or load at a time (save_job.h), so one
 * buffer does. */
static uint8_t s_blob[SAVE_CHUNK_FILE_MAX];

int save_region_of(int c)
{
    return c >= 0 ? c / SAVE_REGION : -((-c - 1) / SAVE_REGION) - 1;
}

int save_region_slot(int cx, int cz)
{
    return (cz - save_region_of(cz) * SAVE_REGION) * SAVE_REGION +
           (cx - save_region_of(cx) * SAVE_REGION);
}

static int slot_cx(int rx, int s)
{
    return rx * SAVE_REGION + s % SAVE_REGION;
}

static int slot_cz(int rz, int s)
{
    return rz * SAVE_REGION + s / SAVE_REGION;
}

bool save_region_path(char out[SAVE_PATH_MAX], const char *dir, int cx, int cz)
{
    char name[32];

    save_region_name(name, save_region_of(cx), save_region_of(cz));
    return save_join(out, dir, name);
}

static bool tmp_path(char out[SAVE_PATH_MAX], const char *path)
{
    int n = snprintf(out, SAVE_PATH_MAX, "%s.tmp", path);

    return n > 0 && n < SAVE_PATH_MAX;
}

/* f's head, for region (rx, rz), into ix: false unless it is sealed and
 * the chunks it lists are the rest of the file, as put() writes them. */
static bool head_read(FILE *f, int rx, int rz, RegionIndex *ix)
{
    uint8_t h[SAVE_REGION_HEAD];
    long size;
    uint32_t at = SAVE_REGION_HEAD;
    int s;

    if (fseek(f, 0, SEEK_END) != 0 || (size = ftell(f)) < SAVE_REGION_HEAD ||
        fseek(f, 0, SEEK_SET) != 0 || fread(h, 1, sizeof h, f) != sizeof h)
        return false;
    g_save_cost.read += (long long)sizeof h;
    if (!sealed_as(h, sizeof h, "BS2R", REGION_VERSION) || (int32_t)get32(h + 8) != rx ||
        (int32_t)get32(h + 12) != rz)
        return false;
    for (s = 0; s < SAVE_REGION_SLOTS; s++) {
        uint32_t off = get32(h + 16 + 8 * s), len = get32(h + 20 + 8 * s);

        /* The chunks lie one after another, in slot order, and fill it. */
        if (len == 0 ? off != 0
                     : off != at || len < SAVE_CHUNK_HEAD + 4 || len > SAVE_CHUNK_FILE_MAX ||
                           len > (uint32_t)size - at)
            return false;
        ix->off[s] = off;
        ix->len[s] = len;
        at += len;
    }
    return at == (uint32_t)size;
}

/* path open, its head in ix; else its .tmp (left by a save cut short
 * between the old file's going and the new one's rename), if that has a
 * whole head; else NULL. */
static FILE *open_head(const char *path, int rx, int rz, RegionIndex *ix)
{
    char tmp[SAVE_PATH_MAX];
    FILE *f;
    int i;

    for (i = 0; i < 2; i++) {
        if (i == 1 && !tmp_path(tmp, path))
            return NULL;
        g_save_cost.opens++;
        f = fopen(i == 0 ? path : tmp, "rb");
        if (f != NULL && head_read(f, rx, rz, ix))
            return f;
        if (f != NULL)
            fclose(f);
    }
    return NULL;
}

/* Is buf (n bytes) a whole chunk file for (cx, cz): sealed, its runs inside
 * it (they and the states after them are checked as it is read)? */
static bool blob_ok(const uint8_t *buf, size_t n, int cx, int cz)
{
    return n >= SAVE_CHUNK_HEAD + 4 && sealed_as(buf, n, "BS2C", CHUNK_VERSION) &&
           (int32_t)get32(buf + 8) == cx && (int32_t)get32(buf + 12) == cz &&
           get32(buf + 16) <= n - SAVE_CHUNK_HEAD - 4;
}

/* Slot s's chunk (cx, cz) of f into buf, if it is there whole. */
static bool blob_read(FILE *f, const RegionIndex *ix, int s, int cx, int cz, uint8_t *buf)
{
    size_t n = ix->len[s];

    if (n == 0 || fseek(f, (long)ix->off[s], SEEK_SET) != 0 || fread(buf, 1, n, f) != n)
        return false;
    g_save_cost.read += (long long)n;
    return blob_ok(buf, n, cx, cz);
}

bool save_region_scan(const char *path, int rx, int rz, SaveChunkSet *set)
{
    RegionIndex ix;
    FILE *f = open_head(path, rx, rz, &ix);
    bool ok = true;
    int s;

    if (f == NULL)
        return true;
    for (s = 0; s < SAVE_REGION_SLOTS; s++)
        if (ix.len[s] != 0)
            ok = save_set_add(set, slot_cx(rx, s), slot_cz(rz, s)) && ok;
    fclose(f);
    return ok;
}

bool save_region_read(const char *path, int cx, int cz, uint8_t *buf, Chunk *c)
{
    char tmp[SAVE_PATH_MAX];
    RegionIndex ix;
    int s = save_region_slot(cx, cz), i;

    /* path, else (missing or this chunk damaged) its .tmp, as v0.3.1 read */
    for (i = 0; i < 2; i++) {
        FILE *f;
        bool ok;

        if (i == 1 && !tmp_path(tmp, path))
            return false;
        g_save_cost.opens++;
        f = fopen(i == 0 ? path : tmp, "rb");
        if (f == NULL)
            continue;
        ok = head_read(f, save_region_of(cx), save_region_of(cz), &ix) &&
             blob_read(f, &ix, s, cx, cz, buf);
        fclose(f);
        if (ok && save_chunk_unpack(buf, (long)ix.len[s], cx, cz, c))
            return true;
    }
    return false;
}

typedef struct {
    int cx, cz;
} Want;

static bool legacy_ok(const uint8_t *buf, long n, void *arg)
{
    const Want *w = arg;

    return n >= 0 && blob_ok(buf, (size_t)n, w->cx, w->cz);
}

/* The v0.3.1 file of chunk (cx, cz) in path's folder: its path into out. */
static bool legacy_path(char out[SAVE_PATH_MAX], const char *path, int cx, int cz)
{
    char dir[SAVE_PATH_MAX], name[32];
    const char *slash = strrchr(path, '/');

    if (slash == NULL)
        return false;
    memcpy(dir, path, (size_t)(slash - path));
    dir[slash - path] = '\0';
    save_chunk_name(name, cx, cz);
    return save_join(out, dir, name);
}

/* That file (or its .tmp) into s_blob, if whole: its size, or 0. */
static size_t legacy_read(const char *path, int cx, int cz)
{
    char file[SAVE_PATH_MAX];
    Want w = {cx, cz};
    long n;

    if (!legacy_path(file, path, cx, cz))
        return 0;
    n = save_read_file(file, s_blob, sizeof s_blob, legacy_ok, &w);
    return n > 0 ? (size_t)n : 0;
}

/* Once the region file holds them: the v0.3.1 files of the chunks in bits. */
static void legacy_remove(const char *path, int rx, int rz, uint32_t bits)
{
    char file[SAVE_PATH_MAX], tmp[SAVE_PATH_MAX];
    int s;

    for (s = 0; s < SAVE_REGION_SLOTS; s++)
        if (((bits >> s) & 1) && legacy_path(file, path, slot_cx(rx, s), slot_cz(rz, s))) {
            g_save_cost.removes++;
            if (remove(file) != 0 && tmp_path(tmp, file)) {
                g_save_cost.removes++;
                remove(tmp);
            }
        }
}

static void head_pack(uint8_t h[SAVE_REGION_HEAD], int rx, int rz, const RegionIndex *ix)
{
    int s;

    put32(h + 8, (uint32_t)rx);
    put32(h + 12, (uint32_t)rz);
    for (s = 0; s < SAVE_REGION_SLOTS; s++) {
        put32(h + 16 + 8 * s, ix->off[s]);
        put32(h + 20 + 8 * s, ix->len[s]);
    }
    seal_as(h, SAVE_REGION_HEAD, "BS2R", REGION_VERSION);
}

/* Slot s's chunk for the file being written, from nw, else the old file,
 * else (a bit in legacy) its v0.3.1 file: where its bytes are, how many
 * (0: none). */
static const uint8_t *pick(int s, int rx, int rz, const SaveRegionNew *nw, int n, FILE *old,
                           const RegionIndex *oi, const char *dst, uint32_t legacy, size_t *len)
{
    int cx = slot_cx(rx, s), cz = slot_cz(rz, s), k;

    for (k = 0; k < n; k++)
        if (nw[k].cx == cx && nw[k].cz == cz) {
            *len = nw[k].n;
            return nw[k].data;
        }
    *len = 0;
    if (old != NULL && blob_read(old, oi, s, cx, cz, s_blob))
        *len = oi->len[s];
    else if ((legacy >> s) & 1)
        *len = legacy_read(dst, cx, cz);
    return *len ? s_blob : NULL;
}

/* dst to be read into *f (NULL: nothing whole), its head in oi: dst, or,
 * if dst is missing or its head is not whole, its .tmp (a save cut short)
 * if that has a whole head, put in dst's place first, so the .tmp is not
 * written over while it holds the only whole copy. *had: a dst is there.
 * False if that .tmp could not be put in place (the write must not go on). */
static bool open_own(const char *dst, const char *tmp, int rx, int rz, RegionIndex *oi, FILE **f,
                     bool *had)
{
    bool whole;

    g_save_cost.opens++;
    *f = fopen(dst, "rb");
    *had = *f != NULL;
    if (*f != NULL && head_read(*f, rx, rz, oi))
        return true;
    if (*f != NULL)
        fclose(*f);
    g_save_cost.opens++;
    *f = fopen(tmp, "rb");
    if (*f == NULL)
        return true;
    whole = head_read(*f, rx, rz, oi);
    fclose(*f);
    *f = NULL;
    if (!whole)
        return true;
    if (*had) {
        g_save_cost.removes++;
        remove(dst);
    }
    g_save_cost.renames++;
    if (rename(tmp, dst) != 0)
        return false;
    *had = true;
    g_save_cost.opens++;
    *f = fopen(dst, "rb");
    return *f != NULL;
}

/* src's chunks, with nw's over them, written to dst by way of dst.tmp.
 * copy: src is another file, only read (or its .tmp, open_head());
 * else src is dst, as open_own() finds it. */
static bool put(const char *src, const char *dst, int rx, int rz, const SaveRegionNew *nw, int n,
                uint32_t legacy, bool copy)
{
    char tmp[SAVE_PATH_MAX];
    uint8_t h[SAVE_REGION_HEAD];
    RegionIndex oi, ni;
    FILE *old, *out;
    uint32_t off = SAVE_REGION_HEAD, gone = 0;
    bool ok, had;
    int s;

    memset(&oi, 0, sizeof oi);
    memset(&ni, 0, sizeof ni);
    if (!tmp_path(tmp, dst) || save_op_fail())
        return false;
    had = false;
    if (copy)
        old = open_head(src, rx, rz, &oi);
    else if (!open_own(dst, tmp, rx, rz, &oi, &old, &had))
        return false;
    if (copy && old == NULL)
        return true; /* nothing whole to copy */
    g_save_cost.opens++;
    out = fopen(tmp, "wb");
    if (out == NULL) {
        if (old != NULL)
            fclose(old);
        return false;
    }
    memset(h, 0, sizeof h); /* the head goes in last: a file cut short has none */
    ok = fwrite(h, 1, sizeof h, out) == sizeof h;
    for (s = 0; ok && s < SAVE_REGION_SLOTS; s++) {
        size_t len;
        const uint8_t *data = pick(s, rx, rz, nw, n, old, &oi, dst, legacy, &len);

        ni.off[s] = data != NULL ? off : 0;
        ni.len[s] = (uint32_t)len;
        if (data == NULL)
            continue;
        if ((legacy >> s) & 1)
            gone |= 1u << s; /* the region file holds it now */
        ok = !save_op_fail() && fwrite(data, 1, len, out) == len; /* (a card full partway) */
        g_save_cost.wrote += (long long)len;
        off += (uint32_t)len;
    }
    if (old != NULL)
        fclose(old);
    head_pack(h, rx, rz, &ni);
    ok = ok && fseek(out, 0, SEEK_SET) == 0 && fwrite(h, 1, sizeof h, out) == sizeof h;
    g_save_cost.wrote += (long long)sizeof h;
    ok = fclose(out) == 0 && ok;
    if (!ok || save_op_fail()) { /* (a test's card full or power cut, save_io.h) */
        if (!save_stopped()) {
            g_save_cost.removes++;
            remove(tmp);
        }
        return false;
    }
    if (had || copy) { /* (Windows will not rename over a file) */
        g_save_cost.removes++;
        remove(dst);
    }
    g_save_cost.renames++;
    if (save_op_fail() || rename(tmp, dst) != 0)
        return false; /* only the .tmp left: it is read, and put in place next time */
    legacy_remove(dst, rx, rz, gone);
    return true;
}

bool save_region_write(const char *path, int rx, int rz, const SaveRegionNew *nw, int n,
                       uint32_t legacy)
{
    return put(path, path, rx, rz, nw, n, legacy, false);
}

bool save_region_copy(const char *from, const char *to, int rx, int rz)
{
    return put(from, to, rx, rz, NULL, 0, 0, true);
}

bool save_region_claim(SaveWorld *sw, int cx, int cz, uint32_t *legacy)
{
    int rx = save_region_of(cx), rz = save_region_of(cz), s;

    *legacy = 0;
    for (s = 0; s < SAVE_REGION_SLOTS; s++)
        if (save_set_has(&sw->legacy, slot_cx(rx, s), slot_cz(rz, s))) {
            *legacy |= 1u << s;
            save_set_remove(&sw->legacy, slot_cx(rx, s), slot_cz(rz, s));
        }
    return save_set_add(&sw->saved, cx, cz) && save_set_add(&sw->regions, rx, rz);
}
