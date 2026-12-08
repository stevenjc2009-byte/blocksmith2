#include "save_job.h"
#include "save_boxes.h"
#include "save_creatures.h"
#include "save_vehicles.h"
#include "save_io.h"
#include "save_prefs.h"
#include "save_region.h"

#include <stdlib.h>
#include <string.h>

/* A save packed to memory, then written (save_job.h). */

/* A new file at the end of the job: name in dir, n bytes to fill. NULL
 * (and the job counts a failure) if the path is too long, the job is full
 * or there is no memory. */
static SaveJobFile *add_file(SaveJob *j, const char *dir, const char *name, size_t n)
{
    SaveJobFile *f;

    if (j->n >= SAVE_JOB_FILES) {
        j->failed++;
        return NULL;
    }
    f = &j->file[j->n];
    memset(f, 0, sizeof *f);
    if (!save_join(f->path, dir, name) || (f->data = malloc(n)) == NULL) {
        j->failed++;
        return NULL;
    }
    f->n = n;
    j->n++;
    return f;
}

typedef struct {
    SaveJob *j;
    SaveWorld *sw;
} Packing;

static bool no_load(void *ctx, Chunk *c, int cx, int cz)
{
    (void)ctx;
    (void)c;
    (void)cx;
    (void)cz;
    return false;
}

/* The store world_save_changed() hands each changed chunk to at take: the
 * chunk's file is packed into the job. True if it was (or, with no memory
 * for it, written at once); false leaves the chunk changed. */
static bool pack_chunk(void *ctx, const Chunk *c, int cx, int cz)
{
    Packing *pk = ctx;
    SaveJob *j = pk->j;
    SaveJobFile *f;
    unsigned char *small;

    if (j->n >= SAVE_JOB_FILES)
        return false;
    f = &j->file[j->n];
    memset(f, 0, sizeof *f);
    if (!save_region_path(f->path, pk->sw->dir, cx, cz))
        return false;
    f->data = malloc(SAVE_CHUNK_FILE_MAX);
    if (f->data == NULL)
        return save_chunk_write(pk->sw, c, cx, cz);
    /* Noted before writing, as save_chunk_write() does. */
    if (!save_region_claim(pk->sw, cx, cz, &f->legacy)) {
        free(f->data);
        f->data = NULL;
        return false;
    }
    f->n = save_chunk_pack(c, cx, cz, f->data);
    small = realloc(f->data, f->n);
    if (small != NULL)
        f->data = small;
    f->chunk = true;
    f->cx = cx;
    f->cz = cz;
    j->n++;
    return true;
}

/* The job's chunk file for (cx, cz), if it has one; NULL if not. */
static SaveJobFile *has_chunk(SaveJob *j, int cx, int cz)
{
    int i;

    for (i = 0; i < j->n; i++)
        if (j->file[i].chunk && j->file[i].cx == cx && j->file[i].cz == cz)
            return &j->file[i];
    return NULL;
}

/* OPT-14b: the chunks put away since the last save, held in here->pend,
 * moved into the job (one put away, then loaded and changed again, is in
 * it already, newer: the held copy is given up). One with no room in the
 * job stays held for the next save. */
static void take_pend(SaveJob *j, SaveWorld *here)
{
    SavePendTable *t = &here->pend;
    int i = 0;

    while (i < t->n) {
        SavePend *e = &t->e[i];
        SaveJobFile *f = has_chunk(j, e->cx, e->cz);

        if (f != NULL) {
            f->legacy |= e->legacy;
            save_pend_drop(here, e->cx, e->cz);
            continue;
        }
        if (j->n >= SAVE_JOB_FILES) {
            i++;
            continue;
        }
        f = &j->file[j->n];
        memset(f, 0, sizeof *f);
        if (!save_region_path(f->path, here->dir, e->cx, e->cz)) {
            i++;
            continue;
        }
        f->data = e->data;
        f->n = e->n;
        f->chunk = true;
        f->cx = e->cx;
        f->cz = e->cz;
        f->legacy = e->legacy;
        f->pend = here;
        j->n++;
        save_pend_out(t, i);
    }
}

void save_job_take_dim(SaveJob *j, World *w, const Creatures *cs, const Rides *rides, SaveWorld *here)
{
    Packing pk = { j, here };
    WorldStore packer = { no_load, pack_chunk, &pk };
    const WorldStore *real = w->store;
    SaveJobFile *f;

    w->store = &packer;
    j->failed += world_save_changed(w);
    w->store = real;
    take_pend(j, here);
    f = add_file(j, here->dir, "boxes.dat", save_boxes_size(&w->boxes)); /* row 5-09 */
    if (f != NULL)
        save_boxes_pack(&w->boxes, f->data);
    if (cs != NULL) { /* row 6-01 */
        f = add_file(j, here->dir, "creatures.dat", save_creatures_size(cs));
        if (f != NULL)
            save_creatures_pack(cs, f->data);
    }
    if (rides != NULL) { /* row 6-06c */
        f = add_file(j, here->dir, "vehicles.dat", save_vehicles_size(rides));
        if (f != NULL)
            save_vehicles_pack(rides, f->data);
    }
}

void save_job_take(SaveJob *j, World *w, const Creatures *cs, const Rides *rides, SaveWorld *sw,
                   const SaveInfo *info, const char *root, const SaveSettings *s)
{
    SaveJobFile *f;

    j->n = 0;
    j->failed = 0;
    if (sw != NULL) {
        save_job_take_dim(j, w, cs, rides, save_here(sw)); /* und-: the underworld's folder while there */
        f = add_file(j, sw->dir, "world.dat", SAVE_INFO_SIZE);
        if (f != NULL)
            save_info_pack(info, f->data);
    } else {
        j->failed++;
    }
    f = add_file(j, root, "settings.dat", SAVE_SETTINGS_SIZE);
    if (f != NULL)
        save_settings_pack(s, f->data);
    if (save_prefs_changed(s)) { /* v0.4.0 (save_prefs.h): only when they moved */
        f = add_file(j, root, "prefs.dat", SAVE_PREFS_SIZE);
        if (f != NULL) {
            save_prefs_pack(s, f->data);
            save_prefs_mark(s);
        }
    }
}

/* Is file i of j a chunk file not written whose region file no chunk
 * before it, not written either, goes to (that one leads the write)? */
static bool leads(const SaveJob *j, int i)
{
    const SaveJobFile *f = &j->file[i];
    int k;

    for (k = 0; k < i; k++) {
        const SaveJobFile *g = &j->file[k];

        if (g->chunk && !g->written && save_region_of(g->cx) == save_region_of(f->cx) &&
            save_region_of(g->cz) == save_region_of(f->cz) && strcmp(g->path, f->path) == 0)
            return false;
    }
    return true;
}

/* File i's chunk and every later one for its region file (not written),
 * written to it in one go; returns how many were written. */
static int write_region(SaveJob *j, int i)
{
    SaveRegionNew nw[SAVE_REGION_SLOTS];
    int at[SAVE_REGION_SLOTS], n = 0, k;
    const SaveJobFile *f = &j->file[i];
    int rx = save_region_of(f->cx), rz = save_region_of(f->cz);
    uint32_t legacy = 0;
    bool ok;

    for (k = i; k < j->n && n < SAVE_REGION_SLOTS; k++) {
        SaveJobFile *g = &j->file[k];

        if (g->chunk && !g->written && g->data != NULL && save_region_of(g->cx) == rx &&
            save_region_of(g->cz) == rz && strcmp(g->path, f->path) == 0) {
            nw[n].cx = g->cx;
            nw[n].cz = g->cz;
            nw[n].data = g->data;
            nw[n].n = g->n;
            legacy |= g->legacy;
            at[n++] = k;
        }
    }
    ok = n > 0 && save_region_write(f->path, rx, rz, nw, n, legacy);
    for (k = 0; k < n; k++)
        j->file[at[k]].written = ok;
    return ok ? n : 0;
}

int save_job_write_rest(SaveJob *j)
{
    int i, got = 0;

    for (i = 0; i < j->n; i++) {
        SaveJobFile *f = &j->file[i];

        if (f->written || f->data == NULL)
            continue;
        if (!f->chunk) {
            f->written = save_write_file(f->path, f->data, f->n);
            got += f->written;
        } else if (leads(j, i)) {
            got += write_region(j, i);
        }
    }
    return got;
}

bool save_job_run(SaveJob *j)
{
    int i;

    save_job_write_rest(j);
    for (i = 0; i < j->n; i++)
        if (!j->file[i].written)
            j->failed++;
    return j->failed == 0;
}

bool save_job_end(SaveJob *j, World *w)
{
    bool ok = j->failed == 0;
    int i;

    for (i = 0; i < j->n; i++) {
        SaveJobFile *f = &j->file[i];

        if (f->chunk && !f->written && f->pend != NULL) { /* OPT-14b: held again */
            save_pend_back(f->pend, f->cx, f->cz, f->data, f->n, f->legacy);
            f->data = NULL;
        } else if (f->chunk && !f->written) {
            WorldSlot *s = &w->slots[world_slot(f->cz)][world_slot(f->cx)];

            if (s->loaded && s->cx == f->cx && s->cz == f->cz)
                s->changed = true;
        }
        free(f->data);
        f->data = NULL;
    }
    j->n = 0;
    return ok;
}

static bool wait_load(void *ctx, Chunk *c, int cx, int cz)
{
    const SaveJobStore *h = ctx;

    if (save_set_has(h->saved, cx, cz))
        (h->wait_read != NULL ? h->wait_read : h->wait)();
    return h->inner->load(h->inner->ctx, c, cx, cz);
}

static bool wait_save(void *ctx, const Chunk *c, int cx, int cz)
{
    const SaveJobStore *h = ctx;

    h->wait();
    return h->inner->save(h->inner->ctx, c, cx, cz);
}

void save_job_store_init(SaveJobStore *h, const WorldStore *inner, const SaveChunkSet *saved,
                         void (*wait)(void))
{
    h->store.load = wait_load;
    h->store.save = wait_save;
    h->store.ctx = h;
    h->inner = inner;
    h->saved = saved;
    h->wait = wait;
    h->wait_read = NULL;
}
