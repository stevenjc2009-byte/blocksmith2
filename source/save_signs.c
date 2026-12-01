#include "save_signs.h"

#include <stdlib.h>
#include <string.h>

#include "save_internal.h"
#include "save_io.h"
#include "world_coords.h"

/* signs.dat's packing and reading (save_signs.h, row 7-10). */

#define SIGNS_VERSION 1u
#define SIGNS_MARK "BS2X"     /* its own mark; no other file has it */
#define SIGNS_MARK_OLD "BS2T" /* files written before it shared stats.dat's mark: still read */

size_t save_signs_size(const Signs *ss)
{
    return SAVE_SIGNS_SIZE((size_t)sign_used(ss));
}

size_t save_signs_pack(const Signs *ss, uint8_t *out)
{
    size_t size = save_signs_size(ss);
    uint8_t *p = out + 12;
    int i, k;

    put32(out + 8, (uint32_t)sign_used(ss));
    for (i = 0; i < SIGN_MAX; i++) {
        const Sign *s = &ss->sign[i];

        if (!s->used)
            continue;
        put32(p, (uint32_t)s->x);
        put32(p + 4, (uint32_t)s->y);
        put32(p + 8, (uint32_t)s->z);
        memset(p + 12, 0, SIGN_LINES * SIGN_LINE_MAX);
        for (k = 0; k < SIGN_LINES; k++) { /* its letters, then 0s */
            size_t len = strlen(s->line[k]);

            memcpy(p + 12 + k * SIGN_LINE_MAX, s->line[k], len < SIGN_LINE_MAX ? len : SIGN_LINE_MAX);
        }
        p += SAVE_SIGN_BYTES;
    }
    seal_as(out, size, SIGNS_MARK, SIGNS_VERSION);
    return size;
}

/* Sign k's bytes in a file. */
static const uint8_t *sign_bytes(const uint8_t *in, uint32_t k)
{
    return in + 12 + k * SAVE_SIGN_BYTES;
}

/* One sign's bytes: inside the world's height, and each line the font's
 * letters up to its end, 0s after. */
static bool sign_ok(const uint8_t *p)
{
    int32_t y = (int32_t)get32(p + 4);
    int k, i;

    if (y < 0 || y >= WORLD_HEIGHT)
        return false;
    for (k = 0; k < SIGN_LINES; k++) {
        const uint8_t *line = p + 12 + k * SIGN_LINE_MAX;
        bool ended = false;

        for (i = 0; i < SIGN_LINE_MAX; i++) {
            if (line[i] == 0)
                ended = true;
            else if (ended || !sign_char_ok((char)line[i]))
                return false;
        }
    }
    return true;
}

bool save_signs_ok(const uint8_t *in, long n)
{
    uint32_t count, i, j;

    if (n < (long)SAVE_SIGNS_SIZE(0))
        return false;
    count = get32(in + 8);
    if (count > SIGN_MAX || n != (long)SAVE_SIGNS_SIZE(count) ||
        !(sealed_as(in, (size_t)n, SIGNS_MARK, SIGNS_VERSION) ||
          sealed_as(in, (size_t)n, SIGNS_MARK_OLD, SIGNS_VERSION)))
        return false;
    for (i = 0; i < count; i++) {
        if (!sign_ok(sign_bytes(in, i)))
            return false;
        for (j = 0; j < i; j++) /* each place once */
            if (memcmp(sign_bytes(in, i), sign_bytes(in, j), 12) == 0)
                return false;
    }
    return true;
}

bool save_signs_unpack(const uint8_t *in, long n, Signs *ss)
{
    uint32_t count, i;
    int k;

    if (!save_signs_ok(in, n))
        return false;
    sign_init(ss);
    count = get32(in + 8);
    for (i = 0; i < count; i++) {
        const uint8_t *p = sign_bytes(in, i);
        Sign *s = &ss->sign[i];

        s->used = true;
        s->x = (int32_t)get32(p);
        s->y = (int32_t)get32(p + 4);
        s->z = (int32_t)get32(p + 8);
        for (k = 0; k < SIGN_LINES; k++) /* sign_free() left every line's end a 0 */
            memcpy(s->line[k], p + 12 + k * SIGN_LINE_MAX, SIGN_LINE_MAX);
    }
    return true;
}

static bool file_ok(const uint8_t *buf, long n, void *arg)
{
    (void)arg;
    return save_signs_ok(buf, n);
}

bool save_signs_read(const SaveWorld *sw, Signs *ss)
{
    char path[SAVE_PATH_MAX];
    uint8_t *buf;
    long n;
    bool ok;

    sign_init(ss);
    buf = malloc(SAVE_SIGNS_MAX); /* one read a world, so no buffer kept */
    if (buf == NULL || !save_join(path, sw->dir, "signs.dat")) {
        free(buf);
        return false;
    }
    n = save_read_file(path, buf, SAVE_SIGNS_MAX, file_ok, NULL);
    ok = n >= 0 && save_signs_unpack(buf, n, ss);
    free(buf);
    return ok;
}

bool save_signs_job_add(SaveJob *j, const Signs *ss, const SaveWorld *sw)
{
    SaveJobFile *f;

    if (ss == NULL || sw == NULL)
        return true;
    if (j->n >= SAVE_JOB_FILES) {
        j->failed++;
        return false;
    }
    f = &j->file[j->n];
    memset(f, 0, sizeof *f);
    f->n = save_signs_size(ss);
    if (!save_join(f->path, sw->dir, "signs.dat") || (f->data = malloc(f->n)) == NULL) {
        j->failed++;
        return false;
    }
    save_signs_pack(ss, f->data);
    j->n++;
    return true;
}
