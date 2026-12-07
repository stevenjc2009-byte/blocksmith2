#include "save_achieve.h"

#include <stdlib.h>
#include <string.h>

#include "save_internal.h"
#include "save_io.h"

/* achievements.dat's packing and reading (save_achieve.h, row 7-07). */

#define ACHIEVE_VERSION 1u

void save_achieve_pack(const Achieve *a, uint8_t out[SAVE_ACHIEVE_SIZE])
{
    put32(out + 8, ACHIEVE_COUNT);
    put32(out + 12, a->earned & ACHIEVE_ALL);
    seal_as(out, SAVE_ACHIEVE_SIZE, "BS2G", ACHIEVE_VERSION);
}

bool save_achieve_ok(const uint8_t *in, long n)
{
    uint32_t count = n == (long)SAVE_ACHIEVE_SIZE ? get32(in + 8) : 0;

    return (count == ACHIEVE_COUNT || count == ACHIEVE_COUNT_V1 || count == ACHIEVE_COUNT_V2) && /* PLAY-10: V2 */
           (get32(in + 12) & ~((1u << count) - 1u)) == 0 && /* no bit past this file's last goal */
           sealed_as(in, SAVE_ACHIEVE_SIZE, "BS2G", ACHIEVE_VERSION);
}

bool save_achieve_unpack(const uint8_t *in, long n, Achieve *a)
{
    achieve_init(a);
    if (!save_achieve_ok(in, n))
        return false;
    a->earned = get32(in + 12);
    return true;
}

static bool file_ok(const uint8_t *buf, long n, void *arg)
{
    (void)arg;
    return save_achieve_ok(buf, n);
}

bool save_achieve_read(const SaveWorld *sw, Achieve *a)
{
    char path[SAVE_PATH_MAX];
    uint8_t buf[SAVE_ACHIEVE_SIZE + 1]; /* a byte over: a longer file reads as too long */
    long n;

    achieve_init(a);
    if (!save_join(path, sw->dir, "achievements.dat"))
        return false;
    n = save_read_file(path, buf, sizeof buf, file_ok, NULL);
    return n >= 0 && save_achieve_unpack(buf, n, a);
}

bool save_achieve_load(const SaveWorld *sw, Achieve *a)
{
    bool ok = save_achieve_read(sw, a);

    if (!ok)
        achieve_seed(a);
    return ok;
}

bool save_achieve_job_add(SaveJob *j, const Achieve *a, const SaveWorld *sw)
{
    SaveJobFile *f;

    if (a == NULL || sw == NULL)
        return true;
    if (j->n >= SAVE_JOB_FILES) {
        j->failed++;
        return false;
    }
    f = &j->file[j->n];
    memset(f, 0, sizeof *f);
    f->n = SAVE_ACHIEVE_SIZE;
    if (!save_join(f->path, sw->dir, "achievements.dat") || (f->data = malloc(f->n)) == NULL) {
        j->failed++;
        return false;
    }
    save_achieve_pack(a, f->data);
    j->n++;
    return true;
}
