#include "save_armor.h"

#include <stdlib.h>
#include <string.h>

#include "save_internal.h"
#include "save_io.h"

/* armor.dat's packing and reading (save_armor.h, PLAY-1). */

#define ARMOR_VERSION 1u

void save_armor_pack(const Armor *a, uint8_t out[SAVE_ARMOR_SIZE])
{
    int p;

    put32(out + 8, ARMOR_PLACES);
    for (p = 0; p < ARMOR_PLACES; p++)
        put32(out + 12 + 4 * p, (uint32_t)a->worn[p]);
    seal_as(out, SAVE_ARMOR_SIZE, "BS2A", ARMOR_VERSION);
}

bool save_armor_ok(const uint8_t *in, long n)
{
    int p;

    if (n != (long)SAVE_ARMOR_SIZE || get32(in + 8) != ARMOR_PLACES ||
        !sealed_as(in, SAVE_ARMOR_SIZE, "BS2A", ARMOR_VERSION))
        return false;
    for (p = 0; p < ARMOR_PLACES; p++) {
        uint32_t id = get32(in + 12 + 4 * p);

        if (id != 0 && (id >= 0x10000u || armor_place((int)id) != p))
            return false;
    }
    return true;
}

bool save_armor_unpack(const uint8_t *in, long n, Armor *a)
{
    int p;

    armor_init(a);
    if (!save_armor_ok(in, n))
        return false;
    for (p = 0; p < ARMOR_PLACES; p++)
        a->worn[p] = (int)get32(in + 12 + 4 * p);
    return true;
}

static bool file_ok(const uint8_t *buf, long n, void *arg)
{
    (void)arg;
    return save_armor_ok(buf, n);
}

bool save_armor_read(const SaveWorld *sw, Armor *a)
{
    char path[SAVE_PATH_MAX];
    uint8_t buf[SAVE_ARMOR_SIZE + 1]; /* a byte over: a longer file reads as too long */
    long n;

    armor_init(a);
    if (!save_join(path, sw->dir, "armor.dat"))
        return false;
    n = save_read_file(path, buf, sizeof buf, file_ok, NULL);
    return n >= 0 && save_armor_unpack(buf, n, a);
}

bool save_armor_job_add(SaveJob *j, const Armor *a, const SaveWorld *sw)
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
    f->n = SAVE_ARMOR_SIZE;
    if (!save_join(f->path, sw->dir, "armor.dat") || (f->data = malloc(f->n)) == NULL) {
        j->failed++;
        return false;
    }
    save_armor_pack(a, f->data);
    j->n++;
    return true;
}
