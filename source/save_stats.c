#include "save_stats.h"

#include <stdlib.h>
#include <string.h>

#include "save_internal.h"
#include "save_io.h"

/* stats.dat's packing and reading (save_stats.h, row 7-06). */

#define STATS_VERSION 1u

void save_stats_pack(const Stats *st, uint8_t out[SAVE_STATS_SIZE])
{
    int i;

    put32(out + 8, STATS_COUNT);
    for (i = 0; i < STATS_COUNT; i++)
        put32(out + 12 + 4 * i, st->n[i]);
    seal_as(out, SAVE_STATS_SIZE, "BS2T", STATS_VERSION);
}

/* How many counts the file holds if it is a whole one (this game's or MECH-24's older
 * ten), else 0. */
static int counts(const uint8_t *in, long n)
{
    if (n == (long)SAVE_STATS_SIZE && get32(in + 8) == STATS_COUNT &&
        sealed_as(in, SAVE_STATS_SIZE, "BS2T", STATS_VERSION))
        return STATS_COUNT;
    if (n == (long)SAVE_STATS_SIZE_V1 && get32(in + 8) == STATS_COUNT_V1 &&
        sealed_as(in, SAVE_STATS_SIZE_V1, "BS2T", STATS_VERSION))
        return STATS_COUNT_V1;
    return 0;
}

bool save_stats_ok(const uint8_t *in, long n)
{
    return counts(in, n) > 0;
}

bool save_stats_unpack(const uint8_t *in, long n, Stats *st)
{
    int i, k = counts(in, n);

    stats_init(st);
    if (k == 0)
        return false;
    for (i = 0; i < k; i++)
        st->n[i] = get32(in + 12 + 4 * i);
    return true;
}

static bool file_ok(const uint8_t *buf, long n, void *arg)
{
    (void)arg;
    return save_stats_ok(buf, n);
}

bool save_stats_read(const SaveWorld *sw, Stats *st)
{
    char path[SAVE_PATH_MAX];
    uint8_t buf[SAVE_STATS_SIZE + 1]; /* a byte over: a longer file reads as too long */
    long n;

    stats_init(st);
    if (!save_join(path, sw->dir, "stats.dat"))
        return false;
    n = save_read_file(path, buf, sizeof buf, file_ok, NULL);
    return n >= 0 && save_stats_unpack(buf, n, st);
}

bool save_stats_job_add(SaveJob *j, const Stats *st, const SaveWorld *sw)
{
    SaveJobFile *f;

    if (st == NULL || sw == NULL)
        return true;
    if (j->n >= SAVE_JOB_FILES) {
        j->failed++;
        return false;
    }
    f = &j->file[j->n];
    memset(f, 0, sizeof *f);
    f->n = SAVE_STATS_SIZE;
    if (!save_join(f->path, sw->dir, "stats.dat") || (f->data = malloc(f->n)) == NULL) {
        j->failed++;
        return false;
    }
    save_stats_pack(st, f->data);
    j->n++;
    return true;
}
